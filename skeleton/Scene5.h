#pragma once
#include <random>
#include <vector>
#include "Scene.h"
#include "RenderUtils.hpp"
#include "GameObjects.h"
#include "ShardSystem.h"
#include "Corridor.h"
#include "DustSystem.h"
#include "windForceGenerator.h"
#include <string>

// Definidos en main.cpp
extern physx::PxPhysics* gPhysics;
extern physx::PxScene* gScene;

// Juego: rompe los cristales antes de que te alcancen.
// Solo los diamantes azules dan bolas.
// ESPACIO lanza una bola, R reinicia. Raton para apuntar.
class Scene5 : public Scene
{
public:
	explicit Scene5(std::string name) : Scene(std::move(name)) {}
	// Al salir del programa no se restaura la vista: la ventana puede no existir ya
	~Scene5() override { releaseObjects(); }

	void init() override {
		// Camara centrada dentro del pasillo, mirando al fondo
		previousEye = GetCamera()->getEye();
		previousDir = GetCamera()->getDir();
		// Apartado del origen para no mezclarse con objetos de otras escenas
		base = physx::PxVec3(500.0f, 0.0f, 0.0f);
		forward = physx::PxVec3(0.0f, 0.0f, -1.0f);
		side = physx::PxVec3(1.0f, 0.0f, 0.0f);
		facing = physx::PxQuat(3.14159265f, physx::PxVec3(0.0f, 1.0f, 0.0f));
		origin = base + physx::PxVec3(0.0f, 6.0f, 0.0f);
		centerY = 5.0f;
		SetCameraView(origin, physx::PxVec3(0.0f, -0.05f, -1.0f).getNormalized());
		previousBackground = SetBackgroundColor(Vector4(0.04f, 0.06f, 0.12f, 1.0f));
		viewActive = true;

		gravity = new gravityForceGenerator(Vector3D(0.0f, -9.8f, 0.0f));
		corridor = new Corridor(base);
		// Suelo fisico (SolidoRigido estatico): los bloques golpeados caen sobre el
		floorSolid = SistemaSolidoRigido::crearCajaEstatica(gPhysics, gScene,
			physx::PxTransform(at(60.0f, 0.0f, -centerY - 0.5f)), physx::PxVec3(12.0f, 0.5f, 75.0f),
			Vector4(0.10f, 0.12f, 0.18f, 1.0f));

		// Polvo ambiental empujado por una corriente de aire, que solo actua dentro de su esfera
		wind = new windForceGenerator(Vector3D(at(18.0f, 0.0f, 0.0f)), 12.0f, Vector3D(4.0f, 0.5f, 0.0f), 0.8f, 0.05f);
		dust = new DustSystem(Vector3D(at(20.0f, 0.0f, 1.0f)));
		dust->addForceGenerator(wind);
		// Sistema de solidos rigidos para los restos de los cristales
		debris = new SistemaSolidoRigido(gPhysics, gScene);

		ammo = 25;
		score = 0;
		time = 0.0f;
		untilSpawn = 0.0f;
		gameOver = false;
		started = false;
		hitMessage = 0.0f;
		updateTitle();
		updateHud();
	}

	void update(double dt) override {
		const float t = static_cast<float>(dt);
		// El jugador no se mueve del centro aunque se pulse WASD (si puede girar la vista)
		if ((GetCamera()->getEye() - origin).magnitudeSquared() > 1e-4f)
			SetCameraView(origin, GetCamera()->getDir());
		sightPose.p = GetCamera()->getEye() + GetCamera()->getDir().getNormalized() * 8.0f;

		hitMessage -= t;

		if (started && !gameOver) {
			time += t;
			untilSpawn -= t;
			if (untilSpawn <= 0.0f) {
				spawn();
				untilSpawn = 1.8f;
			}
		}

		if (!gameOver) corridor->advance(speed() * t);
		if (!gameOver) {
			for (const SolidBlock& s : solids) {
				physx::PxRigidDynamic* d = s.solid->comprobarDinamico();
				physx::PxTransform pose = d->getGlobalPose();
				pose.p += s.velocity * t;
				d->setKinematicTarget(pose);
			}
		}

		// 1) fuerzas e integracion
		gravity->update(dt);
		wind->update(dt);
		dust->update(dt);
		debris->update(t); // vida de los restos y destruccion
		if (!gameOver) {
			for (GlassTarget* g : glass) g->update(dt);
		}
		for (GameBall* b : balls) {
			b->integrate(dt, Integrator::SemiEuler);
			b->age += t;
			if (b->getPos().getY() < GameBall::RADIUS) b->bounce(physx::PxVec3(0.0f, 1.0f, 0.0f), physx::PxVec3(0.0f));
		}
		for (ShardSystem* s : shards) s->update(dt);

		// 2) colisiones, 3) objetos que llegan al jugador, 4) limpieza
		collide();
		if (!gameOver) checkArrivals();
		removeDead();

		if (!gameOver && ammo <= 0 && balls.empty()) {
			gameOver = true;
			updateTitle();
		}

		updateHud();
	}

	void keyPress(unsigned char key, const physx::PxTransform& camera) override {
		if (key == 'r' || key == 'R') {
			cleanup();
			init();
		}
		else if (key == ' ' && !started) {
			started = true; // cierra la pantalla de inicio sin gastar bola
		}
		else if (key == ' ' && !gameOver && ammo > 0) {
			shoot(origin, GetCamera()->getDir().getNormalized());
		}
	}

	void cleanup() override {
		releaseObjects();
		if (viewActive) {
			SetHudText("", "");
			SetCameraView(previousEye, previousDir);
			SetBackgroundColor(previousBackground);
			SetTitle("Simulacion Fisica Videojuegos");
			viewActive = false;
		}
	}

private:
	void releaseObjects() {
		for (GameBall* b : balls) delete b;
		balls.clear();
		for (GlassTarget* g : glass) delete g;
		glass.clear();
		for (SolidBlock& s : solids) delete s.solid;
		solids.clear();
		for (ShardSystem* s : shards) { s->cleanup(); delete s; }
		shards.clear();
		if (dust) { dust->cleanup(); delete dust; dust = nullptr; }
		delete wind;
		wind = nullptr;
		delete debris;
		debris = nullptr;
		delete gravity;
		gravity = nullptr;
		delete corridor;
		corridor = nullptr;
		delete floorSolid;
		floorSolid = nullptr;
		if (sightItem) { sightItem->release(); sightItem = nullptr; }
	}

	// Aumenta poco a poco y se estabiliza a los dos minutos
	float speed() const { return 7.0f + (time < 120.0f ? time * 0.05f : 6.0f); }

	// Punto del pasillo: distancia al jugador, desplazamiento lateral y altura sobre el centro
	physx::PxVec3 at(float distance, float lateral, float height) const {
		physx::PxVec3 p = base + forward * distance + side * lateral;
		p.y = centerY + height;
		return p;
	}

	float depthOf(const physx::PxVec3& p) const { return (p - origin).dot(forward); }

	void shoot(const physx::PxVec3& from, const physx::PxVec3& direction) {
		physx::PxShape* shape = CreateShape(physx::PxSphereGeometry(GameBall::RADIUS));
		RenderItem* item = new RenderItem(shape, Vector4(1.0f, 0.5f, 0.1f, 1.0f));
		shape->release();
		Vector3D dir(direction);
		// Sale un poco por debajo de la vista y apunta a donde marca la mira
		const physx::PxVec3 start = from + direction * 2.0f;
		dir = Vector3D((from + direction * 30.0f - start).getNormalized());
		balls.push_back(new GameBall(item, Vector3D(start), dir));
		--ammo;
		updateTitle();
	}

	void spawn() {
		std::uniform_real_distribution<float> u(0.0f, 1.0f);
		const float kind = u(rng);
		const float lateral = (u(rng) - 0.5f) * 11.0f;
		const float height = (u(rng) - 0.5f) * 3.0f;
		const physx::PxVec3 vel = forward * -speed();

		if (kind < 0.167f) { // diamante (1 de cada 6) sobre pedestal, a un lado del pasillo
			const float edge = u(rng) < 0.5f ? -5.0f : 5.0f;
			GlassTarget* g = new GlassTarget(at(70.0f, edge, height), vel, facing,
				physx::PxVec3(1.0f), Vector4(0.3f, 0.9f, 1.0f, 0.75f));
			g->makeCrystal(0.0f);
			glass.push_back(g);
		}
		else if (kind < 0.444f) { // lamina de cristal
			glass.push_back(new GlassTarget(at(70.0f, lateral, height), vel, facing,
				physx::PxVec3(3.0f, 3.0f, 0.15f), Vector4(0.9f, 0.93f, 0.95f, 0.25f)));
		}
		else if (kind < 0.722f) { // cristal colgado de un muelle, balanceandose
			glass.push_back(new GlassTarget(at(70.0f, lateral, 6.0f), at(70.0f, lateral + 1.5f, 2.2f), vel, facing,
				physx::PxVec3(1.5f, 1.5f, 0.2f), Vector4(0.9f, 0.4f, 0.9f, 0.45f), gravity));
		}
		else { // columna del escenario, a un lado para no pasar por donde esta el jugador
			const physx::PxVec3 half(1.2f, 3.0f, 1.2f);
			const float edge = (u(rng) < 0.5f ? -1.0f : 1.0f) * (3.0f + u(rng) * 3.0f);
			SolidoRigido* s = SistemaSolidoRigido::crearCajaDinamica(gPhysics, gScene,
				physx::PxTransform(at(70.0f, edge, half.y - centerY), facing), half, 1.0f, Vector4(0.9f, 0.3f, 0.2f, 1.0f));
			// Cinematico: ni la gravedad ni los golpes lo mueven, solo nosotros
			s->comprobarDinamico()->setRigidBodyFlag(physx::PxRigidBodyFlag::eKINEMATIC, true);
			solids.push_back({ s, half, vel });
		}
	}

	void collide() {
		for (GameBall* b : balls) {
			const physx::PxVec3 p = b->getPos();
			physx::PxVec3 n;

			for (auto it = glass.begin(); it != glass.end(); ) {
				GlassTarget* g = *it;
				if (sphereHitsBox(p, GameBall::RADIUS, g->getPose(), g->half, n)) {
					const int points = g->hanging() ? 25 : 10;
					score += points;
					if (g->isCrystal()) ammo += 5; // solo los diamantes azules dan bolas
					shatter(g);
					delete g; // el cristal desaparece
					it = glass.erase(it);
					updateTitle();
				}
				else ++it;
			}

			for (const SolidBlock& s : solids) {
				if (sphereHitsBox(p, GameBall::RADIUS, s.solid->getActor()->getGlobalPose(), s.half, n))
					b->bounce(n, s.velocity);
			}
		}
	}

	void shatter(GlassTarget* g) {
		shards.push_back(new ShardSystem(g->getPose(), g->half, g->getVelocity(), g->color, gravity));
		spawnDebris(g->getPose().p, g->getVelocity());
	}

	// Restos rigidos: tres formas con distinto tamano, masa y tensor de inercia
	void spawnDebris(const physx::PxVec3& p, const physx::PxVec3& vel) {
		std::uniform_real_distribution<float> scale(0.7f, 1.3f);
		std::uniform_real_distribution<float> spin(-6.0f, 6.0f);
		const Vector4 color(0.75f, 0.8f, 0.9f, 1.0f);
		const float lifetime = 2.5f;
		const float pi = 3.14159265f;

		auto launch = [&](SolidoRigido* solid, float sideways) {
			physx::PxRigidDynamic* d = solid->comprobarDinamico();
			d->setLinearVelocity(vel + side * sideways + physx::PxVec3(0.0f, 3.0f, 0.0f));
			d->setAngularVelocity(physx::PxVec3(spin(rng), spin(rng), spin(rng)));
			debris->agregar(solid);
			};

		// 1) Caja: tensor calculado a mano con calcularInerciaCaja (densidad 1)
		const physx::PxVec3 half = physx::PxVec3(0.5f, 0.2f, 0.3f) * scale(rng);
		const float boxMass = 8.0f * half.x * half.y * half.z * 1.0f;
		SolidoRigido* box = SistemaSolidoRigido::crearCajaDinamicaInerciaManual(gPhysics, gScene,
			physx::PxTransform(p - side * 0.9f), half, boxMass, SolidoRigido::calcularInerciaCaja(boxMass, half), color, lifetime);
		box->comprobarDinamico()->setActorFlag(physx::PxActorFlag::eDISABLE_GRAVITY, false);
		launch(box, -2.0f);

		// 2) Esfera: I = 2/5 m r^2 en los tres ejes (densidad 3)
		const float r = 0.3f * scale(rng);
		const float sphereMass = 4.0f / 3.0f * pi * r * r * r * 3.0f;
		physx::PxShape* shape = CreateShape(physx::PxSphereGeometry(r));
		physx::PxRigidDynamic* actor = gPhysics->createRigidDynamic(physx::PxTransform(p));
		actor->attachShape(*shape);
		actor->setMass(sphereMass);
		actor->setMassSpaceInertiaTensor(physx::PxVec3(0.4f * sphereMass * r * r));
		gScene->addActor(*actor);
		launch(new SolidoRigido(actor, new RenderItem(shape, actor, color), "esfera", lifetime), 0.0f);
		shape->release();

		// 3) Capsula: masa y tensor que calcula PhysX a partir de la densidad (2)
		const float k = scale(rng);
		shape = CreateShape(physx::PxCapsuleGeometry(0.18f * k, 0.35f * k));
		actor = gPhysics->createRigidDynamic(physx::PxTransform(p + side * 0.9f));
		actor->attachShape(*shape);
		physx::PxRigidBodyExt::updateMassAndInertia(*actor, 2.0f);
		gScene->addActor(*actor);
		launch(new SolidoRigido(actor, new RenderItem(shape, actor, color), "capsula", lifetime), 2.0f);
		shape->release();
	}

	// Cada cristal que llega hasta el jugador sin romper cuesta 5 bolas
	void checkArrivals() {
		for (auto it = glass.begin(); it != glass.end(); ) {
			if (depthOf((*it)->getPose().p) < 3.0f) {
				penalty();
				delete* it;
				it = glass.erase(it);
			}
			else ++it;
		}
	}

	void penalty() {
		ammo = ammo > 5 ? ammo - 5 : 0;
		hitMessage = 1.2f;
		updateTitle();
	}

	void removeDead() {
		for (auto it = balls.begin(); it != balls.end(); ) {
			if ((*it)->age > 4.0f || (*it)->getPos().getY() < centerY - 30.0f) {
				delete* it;
				it = balls.erase(it);
			}
			else ++it;
		}
		// Las columnas desaparecen al quedar detras del jugador
		for (auto it = solids.begin(); it != solids.end(); ) {
			if (depthOf(it->solid->getPosicion()) < -5.0f) {
				delete it->solid;
				it = solids.erase(it);
			}
			else ++it;
		}
		for (auto it = shards.begin(); it != shards.end(); ) {
			if ((*it)->finished()) {
				delete* it;
				it = shards.erase(it);
			}
			else ++it;
		}
	}

	void updateTitle() const {
		std::string title = "BOLAS: " + std::to_string(ammo) + "   PUNTOS: " + std::to_string(score)
			+ "   DISTANCIA: " + std::to_string(corridor ? static_cast<int>(corridor->distance()) : 0) + " m";
		if (gameOver) title += "   FIN - pulsa R";
		SetTitle(title.c_str());
	}

	void updateHud() const {
		const std::string corner = "Bolas: " + std::to_string(ammo) + "   Puntos: " + std::to_string(score);
		std::string center;
		if (gameOver)
			center = "FIN DE LA PARTIDA. Puntos: " + std::to_string(score) + "  (R para reiniciar)";
		else if (!started)
			center = "=== ROMPE EL CRISTAL ===  ESPACIO: lanzar   R: reiniciar\nPulsa ESPACIO para empezar";
		else if (hitMessage > 0.0f)
			center = "Golpe! -5 bolas";
		SetHudText(corner.c_str(), center.c_str());
	}

	std::vector<GameBall*> balls;
	std::vector<GlassTarget*> glass;
	std::vector<SolidBlock> solids;
	std::vector<ShardSystem*> shards;

	gravityForceGenerator* gravity = nullptr;
	SolidoRigido* floorSolid = nullptr;
	Corridor* corridor = nullptr;
	DustSystem* dust = nullptr;
	windForceGenerator* wind = nullptr;
	SistemaSolidoRigido* debris = nullptr;
	RenderItem* sightItem = nullptr;
	physx::PxTransform sightPose;

	physx::PxVec3 origin, base, forward, side;
	physx::PxVec3 previousEye, previousDir;
	Vector4 previousBackground;
	bool viewActive = false;
	physx::PxQuat facing;
	float centerY = 0.0f;

	std::mt19937 rng{ std::random_device{}() };
	int ammo = 0;
	int score = 0;
	float time = 0.0f;
	float untilSpawn = 0.0f;
	bool gameOver = false;
	bool started = false;
	float hitMessage = 0.0f;
};
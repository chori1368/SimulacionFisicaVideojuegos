#pragma once
#include <vector>
#include "RenderUtils.hpp"
#include "Proyectile.h"
#include "gravityForceGenerator.h"
#include "SpringForceGenerator.h"
#include "Practica5/SistemaSolidoRigido.h"

// ---------------- Bola lanzada (Proyectile de la escena 1) ----------------
class GameBall : public Proyectile
{
public:
	static constexpr float RADIUS = 0.4f;

	GameBall(RenderItem* item, const Vector3D& pos, Vector3D& dir)
		: Proyectile(item, pos, dir, 70.0f, 50.0f, 1.0f) {}

	float age = 0.0f;

	// Rebote contra una superficie de normal n que se mueve a surfaceVel
	void bounce(const physx::PxVec3& n, const physx::PxVec3& surfaceVel) {
		const physx::PxVec3 v = physx::PxVec3(vel) - surfaceVel;
		const float vn = v.dot(n);
		if (vn < 0.0f) vel = Vector3D(v - n * (1.5f * vn) + surfaceVel);
	}
};

// Esfera contra caja orientada. Si hay choque devuelve la normal (de la caja hacia la bola).
inline bool sphereHitsBox(const physx::PxVec3& center, float radius, const physx::PxTransform& box,
	const physx::PxVec3& half, physx::PxVec3& normal)
{
	const physx::PxVec3 local = box.transformInv(center);
	physx::PxVec3 closest = local;
	for (int i = 0; i < 3; ++i) {
		if (closest[i] > half[i]) closest[i] = half[i];
		if (closest[i] < -half[i]) closest[i] = -half[i];
	}
	const physx::PxVec3 diff = local - closest;
	if (diff.magnitudeSquared() > radius * radius) return false;
	// Si el centro esta dentro de la caja, se toma la cara frontal
	normal = box.q.rotate(diff.magnitudeSquared() > 1e-6f ? diff.getNormalized() : physx::PxVec3(0.0f, 0.0f, -1.0f));
	return true;
}

// ---------------- Cristal ----------------
// Particula con orientacion, para que las laminas miren al jugador
class GlassBody : public Particle
{
public:
	GlassBody(RenderItem* item, const Vector3D& pos, const Vector3D& v, const physx::PxQuat& q, float m)
		: Particle(item, pos, v, Vector3D(0.f), m, 0.0f) {
		pose.q = q;
	}

	physx::PxTransform getPose() const { return pose; }
	void setOrientation(const physx::PxQuat& q) { pose.q = q; }
};

// Cristal deslizante (masa infinita, avanza en linea recta) o colgado de un muelle.
class GlassTarget
{
public:
	static constexpr int COILS = 5;

	GlassTarget(const physx::PxVec3& pos, const physx::PxVec3& vel, const physx::PxQuat& q,
		const physx::PxVec3& halfSize, const Vector4& col)
		: half(halfSize), color(col)
	{
		body = new GlassBody(makeItem(halfSize, col), Vector3D(pos), Vector3D(vel), q, INFINITE_MASS);
	}

	// Version colgante: anclaje movil (masa infinita) + muelle + gravedad
	GlassTarget(const physx::PxVec3& anchorPos, const physx::PxVec3& pos, const physx::PxVec3& vel,
		const physx::PxQuat& q, const physx::PxVec3& halfSize, const Vector4& col, gravityForceGenerator* g)
		: half(halfSize), color(col), gravity(g)
	{
		body = new GlassBody(makeItem(halfSize, col), Vector3D(pos), Vector3D(vel), q, 1.0f);
		anchor = new GlassBody(makeItem(physx::PxVec3(0.4f), Vector4(0.3f, 0.3f, 0.3f, 1.0f)),
			Vector3D(anchorPos), Vector3D(vel), q, INFINITE_MASS);
		// Muelle corto y rigido: el cristal se queda alto aunque SpringForceGenerator
		// normalice o no el vector
		spring = new SpringForceGenerator(8.0, 3.0, anchor);
		spring->addAfeccted(body);
		gravity->addAfeccted(body);

		for (int i = 0; i < COILS; ++i) {
			physx::PxShape* shape = CreateShape(physx::PxSphereGeometry(0.15f));
			coils[i] = new RenderItem(shape, &coilPose[i], Vector4(0.8f, 0.8f, 0.2f, 1.0f));
			shape->release();
		}
		placeCoils();
	}

	~GlassTarget() {
		if (gravity) gravity->removeAfeccted(body);
		delete spring;
		delete body;
		delete anchor;
		for (RenderItem* c : coils) if (c) c->release();
		if (pedestal) pedestal->release();
	}

	GlassTarget(const GlassTarget&) = delete;
	GlassTarget& operator=(const GlassTarget&) = delete;

	bool hanging() const { return spring != nullptr; }
	bool isCrystal() const { return crystal; }

	// Convierte el cristal en un diamante que gira sobre un pedestal
	void makeCrystal(float floorY) {
		crystal = true;
		const physx::PxVec3 p = body->getPose().p;
		pedestalHeight = (p.y - floorY - 1.7f) * 0.5f;
		if (pedestalHeight < 0.1f) pedestalHeight = 0.1f;
		physx::PxShape* shape = CreateShape(physx::PxBoxGeometry(0.25f, pedestalHeight, 0.25f));
		pedestal = new RenderItem(shape, &pedestalPose, Vector4(0.7f, 0.75f, 0.8f, 1.0f));
		shape->release();
		facing = body->getPose().q;
		placeCrystal();
	}

	// Las fuerzas se aplican antes de integrar (la gravedad la actualiza la escena)
	void update(double dt) {
		if (spring) spring->update(dt);
		body->integrate(dt, Integrator::SemiEuler);
		if (crystal) {
			spin += static_cast<float>(dt) * 1.5f;
			placeCrystal();
		}
		if (anchor) {
			anchor->integrate(dt, Integrator::SemiEuler);
			placeCoils();
		}
	}

	physx::PxTransform getPose() const { return body->getPose(); }
	physx::PxVec3 getVelocity() const { return body->getVelocity(); }

	const physx::PxVec3 half;
	const Vector4 color;

private:
	static RenderItem* makeItem(const physx::PxVec3& h, const Vector4& col) {
		physx::PxShape* shape = CreateShape(physx::PxBoxGeometry(h));
		RenderItem* item = new RenderItem(shape, col);
		shape->release();
		return item;
	}

	void placeCrystal() {
		// Cubo apoyado sobre un vertice, girando alrededor de la vertical.
		// Cuaterniones definidos a mano: q = (n * sin(a/2), cos(a/2)); PxQuat recibe (x, y, z, w)
		const float ax = 0.6155f; // 35.26 grados sobre X
		const float az = 0.7854f; // 45 grados sobre Z
		const physx::PxQuat giro(0.0f, sinf(spin * 0.5f), 0.0f, cosf(spin * 0.5f));
		const physx::PxQuat inclinaX(sinf(ax * 0.5f), 0.0f, 0.0f, cosf(ax * 0.5f));
		const physx::PxQuat inclinaZ(0.0f, 0.0f, sinf(az * 0.5f), cosf(az * 0.5f));
		body->setOrientation(facing * giro * inclinaX * inclinaZ);
		physx::PxVec3 p = body->getPose().p;
		p.y -= 1.7f + pedestalHeight;
		pedestalPose = physx::PxTransform(p);
	}

	void placeCoils() {
		const physx::PxVec3 a = anchor->getPose().p;
		const physx::PxVec3 b = body->getPose().p;
		for (int i = 0; i < COILS; ++i)
			coilPose[i] = physx::PxTransform(a + (b - a) * ((i + 1) / float(COILS + 1)));
	}

	GlassBody* body = nullptr;
	GlassBody* anchor = nullptr;
	SpringForceGenerator* spring = nullptr;
	gravityForceGenerator* gravity = nullptr;
	RenderItem* coils[COILS] = {};
	physx::PxTransform coilPose[COILS];

	bool crystal = false;
	float spin = 0.0f;
	float pedestalHeight = 0.0f;
	physx::PxQuat facing;
	physx::PxTransform pedestalPose;
	RenderItem* pedestal = nullptr;
};

// ---------------- Bloque solido (SolidoRigido de la practica 5) ----------------
// Parte del escenario: es cinematico, las bolas rebotan en el y no lo mueven.
struct SolidBlock
{
	SolidoRigido* solid;
	physx::PxVec3 half;
	physx::PxVec3 velocity;
};
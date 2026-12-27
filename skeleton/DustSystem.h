#pragma once
#include "ParticleSystem.h"

// Segundo generador de particulas: motas de polvo ambiental.
// Posicion, velocidad, vida y ritmo de emision siguen distribuciones normales; la masa, una uniforme.
// Cada mota muere al agotar su vida o al salir del cubo de arista "limit".
class DustSystem : public ParticleSystem
{
public:
	explicit DustSystem(const Vector3D& centre)
		: ParticleSystem(Vector3D(0.0f, -0.3f, 0.0f), centre, 30.0f)
	{
		pos_dist = std::normal_distribution<float>(0.0f, 5.0f);
		speed_dist = std::normal_distribution<float>(1.0f, 0.2f);
		dir_dist = std::normal_distribution<float>(0.0f, 0.3f);
		lifetime_dist = std::normal_distribution<float>(4.0f, 1.0f);
		part_gen_dist = std::normal_distribution<float>(1.5f, 0.3f);
		maxParticles = 80;
	}

protected:
	void createParticle() override {
		const Vector3D p(pos.getX() + pos_dist(generator), pos.getY() + pos_dist(generator), pos.getZ() + pos_dist(generator));
		const Vector3D v = Vector3D(dir.getX() + dir_dist(generator), dir.getY() + dir_dist(generator),
			dir.getZ() + dir_dist(generator)) * speed_dist(generator);

		// Masas distintas: con el mismo viento, las ligeras aceleran mas
		const float m = mass_dist(generator);

		physx::PxShape* shape = CreateShape(physx::PxSphereGeometry(0.03f + 0.02f * m));
		RenderItem* item = new RenderItem(shape, Vector4(0.8f, 0.85f, 1.0f, 0.6f));
		shape->release();

		Particle* particle = new Particle(item, p, v, Vector3D(0.0f), m, lifetime_dist(generator));
		particles.push_back(particle);
		for (forceGenerator* gen : generators) gen->addAfeccted(particle);
	}

private:
	std::uniform_real_distribution<float> mass_dist{ 0.3f, 2.0f };
};

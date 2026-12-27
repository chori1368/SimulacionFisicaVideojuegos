#pragma once
#include "ParticleSystem.h"
#include "gravityForceGenerator.h"
#include "ExplosionForceGenerator.h"

// Estallido de esquirlas: emite todas sus particulas de golpe y no vuelve a generar.
// Las empuja un ExplosionForceGenerator propio y caen con la gravedad de la escena.
class ShardSystem : public ParticleSystem
{
public:
	ShardSystem(const physx::PxTransform& pose, const physx::PxVec3& half, const physx::PxVec3& baseVel,
		const Vector4& color, gravityForceGenerator* gravity)
		: ParticleSystem(Vector3D(0.f), Vector3D(pose.p), 0.0f, 1.0f, gravity),
		explosion(Vector3D(pose.p), 8.0f, 25.0f, 0.1f)
	{
		addForceGenerator(&explosion);

		std::uniform_real_distribution<float> u(-1.0f, 1.0f);
		std::uniform_real_distribution<float> life(0.8f, 1.6f);
		std::uniform_real_distribution<float> mass(0.5f, 1.5f);
		for (int i = 0; i < 40; ++i) {
			physx::PxVec3 offset = pose.q.rotate(physx::PxVec3(u(generator) * half.x, u(generator) * half.y, u(generator) * half.z));
			// La fuerza va con 1/r^2: nada demasiado cerca del centro
			const float r = offset.magnitude();
			if (r < 0.01f) offset = physx::PxVec3(0.0f, 0.6f, 0.0f);
			else if (r < 0.6f) offset *= 0.6f / r;

			physx::PxShape* shape = CreateShape(physx::PxBoxGeometry(0.18f, 0.18f, 0.05f));
			RenderItem* item = new RenderItem(shape, color);
			shape->release(); // el RenderItem ya tiene su referencia

			Particle* p = new Particle(item, Vector3D(pose.p + offset), Vector3D(baseVel + offset * 3.0f),
				Vector3D(0.f), mass(generator), life(generator));
			particles.push_back(p);
			for (forceGenerator* gen : generators) gen->addAfeccted(p);
		}
		explosion.triggerExplosion();
	}

	void update(double t) override {
		explosion.update(t);
		for (auto it = particles.begin(); it != particles.end(); ) {
			Particle* p = *it;
			if (p->getlife() > 0.0f) {
				p->setlife(p->getlife() - static_cast<float>(t));
				p->integrate(t, Integrator::SemiEuler);
				++it;
			}
			else {
				for (forceGenerator* gen : generators) gen->removeAfeccted(p);
				delete p;
				it = particles.erase(it);
			}
		}
	}

	bool finished() const { return particles.empty(); }

private:
	ExplosionForceGenerator explosion;
};
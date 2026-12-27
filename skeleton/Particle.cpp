#include <cmath>
#include "Particle.h"

Particle::Particle(RenderItem* item, const Vector3D& Pos, const Vector3D& Vel, const Vector3D& Xlr8, const float Mass, const float Life)
	:renderItem(item), pose(Pos), vel(Vel), baseAccel(Xlr8), accel(Xlr8), force(0.0f), poset(Pos), life(Life) {
	setMass(Mass);
	renderItem->transform = &pose;
}

Particle::~Particle()
{
	if (renderItem) {
		renderItem->release();
		renderItem = nullptr;
	}
}

void Particle::setMass(float m) {
	// !(m > 0) tambien detecta NaN
	if (!(m > 0.0f)) {
		std::cerr << "[Particle] Masa no valida (" << m << "), se usa " << MIN_MASS << std::endl;
		m = MIN_MASS;
	}
	mass = m;
	inverseMass = std::isinf(m) ? 0.0f : 1.0f / m;
	if (hasInfiniteMass()) clearForces();
}

void Particle::integrate(double t, Integrator integrator) {
	if (t <= 0.0) return;

	// Con masa infinita no hay aceleración (ni gravedad ni fuerzas)
	if (hasInfiniteMass()) {
		accel = Vector3D(0.0f);
	}
	else {
		// Comenzar con la aceleración base (gravedad) y añadir las fuerzas
		accel = baseAccel;
		accel += force * inverseMass;
	}

	// Si se usa otro integrador, la posición anterior de Verlet deja de ser válida
	if (integrator != Integrator::Verlet) verletStarted = false;

	switch (integrator) {
	case (Integrator::Euler):
		integrateEuler(t);
		break;
	case (Integrator::SemiEuler):
		integrateSemiEuler(t);
		break;
	case (Integrator::Verlet):
		integrateVerlet(t);
		break;
	}

	clearForces();
}

void Particle::integrateEuler(double t)
{
	// Euler

	pose.p = pose.p + vel * t;

	vel = vel + accel * t;

	if (!hasInfiniteMass()) vel = vel * std::pow(DAMPING, t);

}

void Particle::integrateSemiEuler(double t)
{
	// Euler semi-implicito

	vel = vel + accel * t;

	if (!hasInfiniteMass()) vel = vel * std::pow(DAMPING, t);

	pose.p = pose.p + vel * t;
}

void Particle::integrateVerlet(double t)
{
	const float h = static_cast<float>(t);
	const float damping = hasInfiniteMass() ? 1.0f : std::pow(DAMPING, h);
	const Vector3D current = pose.p;

	Vector3D next = current;
	if (!verletStarted) {
		// Primer paso: aún no existe x_{n-1}. Paso de Euler más el término 1/2*a*h^2,
		// sin el cual el método entero se queda en orden 1
		next += vel * (h * std::sqrt(damping));
		next += accel * (0.5f * h * h);
		verletStarted = true;
	}
	else {
		// x_{n+1} = x_n + (x_n - x_{n-1}) * damping + a * h^2 * (1 + damping) / 2
		next += (current - poset) * damping;
		next += accel * (0.5f * h * h * (1.0f + damping));
	}

	// Verlet no usa la velocidad, pero el viento y el torbellino sí la leen
	vel = (next - current) * (std::sqrt(damping) / h);
	vel += accel * (0.5f * h);

	poset = current;
	pose.p = next;
}
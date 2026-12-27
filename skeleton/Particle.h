#pragma once
#include "Vector3D.h"
#include "RenderUtils.hpp"
#include <iostream>
#include <limits>

enum Integrator
{
	Euler,
	SemiEuler,
	Verlet
};
constexpr float DAMPING = 0.99f;
// Masa infinita: la particula no responde a fuerzas ni a la gravedad
constexpr float INFINITE_MASS = std::numeric_limits<float>::infinity();
// Masa minima: sustituye a masas nulas, negativas o NaN, que no son validas
constexpr float MIN_MASS = 0.001f;

class Particle
{
public:
	Particle(RenderItem* item, const Vector3D& Pos, const Vector3D& Vel, const Vector3D& Xlr8, const float Mass, const float life);
	virtual ~Particle();

	virtual void integrate(double t, Integrator i);

	virtual float getlife() { return life; };
	virtual void setlife(float Life) { life = Life; };
	virtual Vector3D getPos() { return pose.p; };
	virtual Vector3D getVelocity() const { return vel; }

	virtual float getMass() const { return mass; }
	float getInverseMass() const { return inverseMass; }
	bool hasInfiniteMass() const { return inverseMass == 0.0f; }
	void setMass(float m);
	virtual void setBaseAcceleration(const Vector3D& a) { baseAccel = a; }
	virtual void addForce(const Vector3D& f) { if (!hasInfiniteMass()) force += f; }
	virtual void clearForces() { force = Vector3D(0.0f); }

protected:
	Vector3D vel;
	physx::PxTransform pose;
	Vector3D poset;

	Vector3D accel;
	Vector3D baseAccel;
	Vector3D force;

	RenderItem* renderItem;
	float mass;
	float inverseMass;
	bool verletStarted = false; // false: hay que arrancar Verlet con un paso de Euler
	float life;

	virtual void integrateEuler(double t);
	virtual void integrateSemiEuler(double t);
	virtual void integrateVerlet(double t);
};
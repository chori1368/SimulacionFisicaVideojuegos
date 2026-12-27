#pragma once
#include "particle.h"
constexpr float GRAVITY = -9.81f;

class Proyectile : public Particle
{
public:
    Proyectile(RenderItem* item, const Vector3D& Pos, Vector3D& dir, float realVel, float simVel, float mass);

private:
    float simMass;
    float simGravity;
};
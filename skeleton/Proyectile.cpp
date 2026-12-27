#include "Proyectile.h"

Proyectile::Proyectile(RenderItem* item, const Vector3D& Pos, Vector3D& dir, float realVel, float simVel, float mass)
    : Particle(item, Pos, 0, 0, 1.0f, 0)
{
    // El offset de velocidad puede dejarla en 0 o negativa: evita dividir por cero
    if (realVel < 1.0f) realVel = 1.0f;

    // Masa escalada para conservar la energia cinetica, gravedad para conservar la trayectoria
    simMass = (mass * realVel * realVel) / (simVel * simVel);
    simGravity = GRAVITY * ((simVel * simVel) / (realVel * realVel));

    setMass(simMass);
    // Como aceleracion base, la gravedad vale para cualquier integrador
    setBaseAcceleration(Vector3D(0.f, simGravity, 0.f));

    vel = dir * simVel;
}
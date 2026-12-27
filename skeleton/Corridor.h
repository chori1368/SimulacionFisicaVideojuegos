#pragma once
#include <vector>
#include "RenderUtils.hpp"

// Decorado del pasillo infinito: arcos y lineas de suelo que avanzan hacia el jugador.
// Al quedar detras de el, cada tramo se recoloca al fondo, asi que nunca se acaba.
class Corridor
{
public:
	static constexpr int SEGMENTS = 14;
	static constexpr float SPACING = 10.0f;

	explicit Corridor(const physx::PxVec3& start) : origin(start) {
		// Los RenderItem guardan punteros a estas transformadas: no redimensionar despues
		poses.resize(SEGMENTS * PIECES + 2);
		for (int s = 0; s < SEGMENTS; ++s) {
			const float z = s * SPACING;
			add(physx::PxVec3(0.5f, 6.0f, 0.5f), -10.5f, 6.0f, z);  // pilar izquierdo
			add(physx::PxVec3(0.5f, 6.0f, 0.5f), 10.5f, 6.0f, z);   // pilar derecho
			add(physx::PxVec3(11.0f, 0.4f, 0.5f), 0.0f, 12.4f, z);  // viga del techo
			add(physx::PxVec3(10.0f, 0.03f, 0.15f), 0.0f, 0.03f, z); // linea del suelo
			add(physx::PxVec3(0.1f, 1.5f, 2.0f), -12.0f, 1.5f, z + SPACING * 0.5f); // panel izquierdo
			add(physx::PxVec3(0.1f, 1.5f, 2.0f), 12.0f, 1.5f, z + SPACING * 0.5f);  // panel derecho
		}
		// Railes continuos a los lados (no se mueven)
		add(physx::PxVec3(0.15f, 0.15f, 75.0f), -10.0f, 0.15f, 65.0f);
		add(physx::PxVec3(0.15f, 0.15f, 75.0f), 10.0f, 0.15f, 65.0f);
		recolor(0);
	}

	~Corridor() {
		for (RenderItem* item : items) item->release();
	}

	Corridor(const Corridor&) = delete;
	Corridor& operator=(const Corridor&) = delete;

	// Avanza el decorado "step" metros
	void advance(float step) {
		for (int i = 0; i < SEGMENTS * PIECES; ++i) {
			poses[i].p.z += step; // el pasillo mira hacia -z
			if (poses[i].p.z > origin.z + SPACING) poses[i].p.z -= SEGMENTS * SPACING;
		}
		travelled += step;
		recolor(static_cast<int>(travelled / 200.0f));
	}

	float distance() const { return travelled; }

private:
	static constexpr int PIECES = 6;

	void add(const physx::PxVec3& half, float x, float y, float depth) {
		physx::PxTransform& pose = poses[items.size()];
		pose = physx::PxTransform(origin + physx::PxVec3(x, y, -depth));
		physx::PxShape* shape = CreateShape(physx::PxBoxGeometry(half));
		items.push_back(new RenderItem(shape, &pose, Vector4(1.0f, 1.0f, 1.0f, 1.0f)));
		shape->release();
	}

	// Como en Smash Hit, cada cierto tramo cambia el color del escenario
	void recolor(int room) {
		if (room == currentRoom) return;
		currentRoom = room;
		static const float palette[3][3] = { {0.25f, 0.45f, 0.65f}, {0.55f, 0.30f, 0.55f}, {0.25f, 0.55f, 0.45f} };
		const float* c = palette[room % 3];
		for (size_t i = 0; i < items.size(); ++i) {
			const int piece = static_cast<int>(i) % PIECES;
			const bool light = i >= size_t(SEGMENTS * PIECES) || piece == 3; // railes y lineas
			const float f = light ? 1.6f : (piece >= 4 ? 0.6f : 1.0f);
			items[i]->color = Vector4(c[0] * f, c[1] * f, c[2] * f, 1.0f);
		}
	}

	physx::PxVec3 origin;
	std::vector<physx::PxTransform> poses;
	std::vector<RenderItem*> items;
	float travelled = 0.0f;
	int currentRoom = -1;
};

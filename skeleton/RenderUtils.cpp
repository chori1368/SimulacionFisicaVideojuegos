#include <vector>
#include <string>

#include "PxPhysicsAPI.h"

#include "core.hpp"
#include "RenderUtils.hpp"


using namespace physx;

extern void initPhysics(bool interactive);
extern void stepPhysics(bool interactive, double t);
extern void cleanupPhysics(bool interactive);
extern void keyPress(unsigned char key, const PxTransform& camera);
extern PxPhysics* gPhysics;
extern PxMaterial* gMaterial;

std::vector<const RenderItem*> gRenderItems;

std::string gHudCorner;
std::string gHudCenter;

double PCFreq = 0.0;
__int64 CounterStart = 0;
__int64 CounterLast = 0;

void StartCounter()
{
	LARGE_INTEGER li;
	if (!QueryPerformanceFrequency(&li))
		return;

	PCFreq = double(li.QuadPart) /*/ 1000.0*/;

	QueryPerformanceCounter(&li);
	CounterStart = li.QuadPart;
	CounterLast = CounterStart;
}

double GetCounter()
{
	LARGE_INTEGER li;
	QueryPerformanceCounter(&li);
	double t = double(li.QuadPart - CounterLast) / PCFreq;
	CounterLast = li.QuadPart;
	return t;
}

namespace
{
	Camera* sCamera;

	void motionCallback(int x, int y)
	{
		sCamera->handleMotion(x, y);
	}

	void keyboardCallback(unsigned char key, int x, int y)
	{
		if (key == 27)
			exit(0);

		if (!sCamera->handleKey(key, x, y))
			keyPress(key, sCamera->getTransform());
	}

	void mouseCallback(int button, int state, int x, int y)
	{
		sCamera->handleMouse(button, state, x, y);
	}

	// Flechas: giran la vista, igual que arrastrar con el raton
	void specialCallback(int key, int, int)
	{
		const float STEP = 0.04f; // radianes por pulsacion (se repite al mantener)
		PxVec3 dir = sCamera->getDir();
		const PxVec3 up(0.0f, 1.0f, 0.0f);
		const PxVec3 right = dir.cross(up).getNormalized();

		switch (key)
		{
		case GLUT_KEY_LEFT:  dir = PxQuat(STEP, up).rotate(dir); break;
		case GLUT_KEY_RIGHT: dir = PxQuat(-STEP, up).rotate(dir); break;
		case GLUT_KEY_UP:    dir = PxQuat(STEP, right).rotate(dir); break;
		case GLUT_KEY_DOWN:  dir = PxQuat(-STEP, right).rotate(dir); break;
		default: return;
		}

		// Sin llegar a mirar en vertical, donde el giro lateral deja de estar definido
		if (PxAbs(dir.y) > 0.95f) return;

		const PxVec3 eye = sCamera->getEye();
		delete sCamera;
		sCamera = new Camera(eye, dir);
	}

	void idleCallback()
	{
		glutPostRedisplay();
	}

	float stepTime = 0.0f;
	//#define FIXED_STEP

	// Escribe una linea en pixeles, con sombra para que se lea sobre cualquier fondo
	void drawLine(int x, int y, const std::string& text, void* font)
	{
		for (int shadow = 1; shadow >= 0; --shadow)
		{
			if (shadow) glColor3f(0.0f, 0.0f, 0.0f);
			else glColor3f(1.0f, 1.0f, 1.0f);
			glRasterPos2i(x + 2 * shadow, y - 2 * shadow);
			for (char c : text)
				glutBitmapCharacter(font, c);
		}
	}

	void drawHud()
	{
		if (gHudCorner.empty() && gHudCenter.empty()) return;

		const int width = glutGet(GLUT_WINDOW_WIDTH);
		const int height = glutGet(GLUT_WINDOW_HEIGHT);

		// Proyeccion 2D en pixeles, sin luces ni profundidad
		glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
		glDisable(GL_LIGHTING);
		glDisable(GL_DEPTH_TEST);
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadIdentity();
		glOrtho(0.0, width, 0.0, height, -1.0, 1.0);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glLoadIdentity();

		drawLine(20, height - 40, gHudCorner, GLUT_BITMAP_HELVETICA_18);

		// El mensaje central, linea a linea, un poco por encima de la mira
		int y = height * 65 / 100;
		size_t start = 0;
		while (start < gHudCenter.size())
		{
			size_t end = gHudCenter.find('\n', start);
			if (end == std::string::npos) end = gHudCenter.size();
			const std::string line = gHudCenter.substr(start, end - start);

			int lineWidth = 0;
			for (char c : line)
				lineWidth += glutBitmapWidth(GLUT_BITMAP_TIMES_ROMAN_24, c);
			drawLine((width - lineWidth) / 2, y, line, GLUT_BITMAP_TIMES_ROMAN_24);

			y -= 36;
			start = end + 1;
		}

		glPopMatrix();
		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
		glPopAttrib();
	}

	void renderCallback()
	{
		double t = GetCounter();
#ifdef FIXED_STEP
		if (t < (1.0f / 30.0f))
		{
			fprintf(stderr, "Time: %f\n", stepTime);
			stepTime += t;
		}
		else
			stepTime = 1.0f / 30.0f;

		if (stepTime >= (1.0f / 30.0f))
		{
			stepPhysics(true, stepTime);
			stepTime = 0.0f;
		}
#else
		stepPhysics(true, t);
#endif

		startRender(sCamera->getEye(), sCamera->getDir());

		//fprintf(stderr, "Num Render Items: %d\n", static_cast<int>(gRenderItems.size()));
		for (int pass = 0; pass < 2; ++pass)
		{
			if (pass == 1)
			{
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				glDepthMask(GL_FALSE);
			}
			for (auto it = gRenderItems.begin(); it != gRenderItems.end(); ++it)
			{
				const RenderItem* obj = (*it);
				// Primera pasada: opacos. Segunda: transparentes
				if ((obj->color.w < 1.0f) != (pass == 1)) continue;
				auto objTransform = obj->transform;
				if (!objTransform)
				{
					auto actor = obj->actor;
					if (actor)
					{
						renderShape(*obj->shape, actor->getGlobalPose(), obj->color);
						continue;
					}
				}
				renderShape(*obj->shape, objTransform ? *objTransform : physx::PxTransform(PxIdentity), obj->color);
			}
		}
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);

		//PxScene* scene;
		//PxGetPhysics().getScenes(&scene, 1);
		//PxU32 nbActors = scene->getNbActors(PxActorTypeFlag::eRIGID_DYNAMIC | PxActorTypeFlag::eRIGID_STATIC);
		//if (nbActors)
		//{
		//	std::vector<PxRigidActor*> actors(nbActors);
		//	scene->getActors(PxActorTypeFlag::eRIGID_DYNAMIC | PxActorTypeFlag::eRIGID_STATIC, reinterpret_cast<PxActor**>(&actors[0]), nbActors);
		//	renderActors(&actors[0], static_cast<PxU32>(actors.size()), true, Vector4(1.0f, 0.0f, 0.0f, 1.0f));
		//}

		drawHud();

		finishRender();
	}

	void exitCallback(void)
	{
		delete sCamera;
		cleanupPhysics(true);
	}
}

void renderLoop()
{
	StartCounter();
	sCamera = new Camera(PxVec3(50.0f, 50.0f, 50.0f), PxVec3(-0.6f, -0.2f, -0.7f));

	setupDefaultWindow("Simulacion Fisica Videojuegos");
	setupDefaultRenderState();

	// Ventana grande: el 85% de la pantalla, centrada
	const int screenW = glutGet(GLUT_SCREEN_WIDTH);
	const int screenH = glutGet(GLUT_SCREEN_HEIGHT);
	if (screenW > 0 && screenH > 0)
	{
		const int width = screenW * 85 / 100;
		const int height = screenH * 85 / 100;
		glutReshapeWindow(width, height);
		glutPositionWindow((screenW - width) / 2, (screenH - height) / 2);
	}

	glutIdleFunc(idleCallback);
	glutDisplayFunc(renderCallback);
	glutKeyboardFunc(keyboardCallback);
	glutSpecialFunc(specialCallback);
	glutMouseFunc(mouseCallback);
	glutMotionFunc(motionCallback);
	motionCallback(0, 0);

	atexit(exitCallback);

	initPhysics(true);
	glutMainLoop();
}

void RegisterRenderItem(const RenderItem* _item)
{
	gRenderItems.push_back(_item);
}

void DeregisterRenderItem(const RenderItem* _item)
{
	auto it = find(gRenderItems.begin(), gRenderItems.end(), _item);
	gRenderItems.erase(it);
}

double GetLastTime()
{
	double t = double(CounterLast - CounterStart) / PCFreq;
	return t;
}

Camera* GetCamera()
{
	return sCamera;
}

void SetCameraView(const PxVec3& eye, const PxVec3& dir)
{
	delete sCamera;
	sCamera = new Camera(eye, dir);
}

Vector4 SetBackgroundColor(const Vector4& color)
{
	GLfloat old[4];
	glGetFloatv(GL_COLOR_CLEAR_VALUE, old);
	glClearColor(color.x, color.y, color.z, color.w);
	return Vector4(old[0], old[1], old[2], old[3]);
}

void SetHudText(const char* corner, const char* center)
{
	gHudCorner = corner;
	gHudCenter = center;
}

void SetTitle(const char* title)
{
	glutSetWindowTitle(title);
}

PxShape* CreateShape(const PxGeometry& geo, const PxMaterial* mat)
{
	if (mat == nullptr)
		mat = gMaterial; // Default material

	PxShape* shape = gPhysics->createShape(geo, *mat);
	return shape;
}
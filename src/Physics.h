#pragma once
#include <btBulletDynamicsCommon.h>

class Physics
{
public:
    btDiscreteDynamicsWorld *world = nullptr;
    btRigidBody *ground = nullptr;
    btRigidBody *box = nullptr;

    void Init();
    void Step(float deltaTime);
    void Shutdown();
    float GetBoxX();
    float GetBoxY();
    float GetBoxZ();
};
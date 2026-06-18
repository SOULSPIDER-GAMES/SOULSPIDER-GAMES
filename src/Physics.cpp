#include "Physics.h"
#include <iostream>

void Physics::Init()
{
    auto *broadphase = new btDbvtBroadphase();
    auto *collisionConfig = new btDefaultCollisionConfiguration();
    auto *dispatcher = new btCollisionDispatcher(collisionConfig);
    auto *solver = new btSequentialImpulseConstraintSolver();

    world = new btDiscreteDynamicsWorld(
        dispatcher, broadphase, solver, collisionConfig);
    world->setGravity(btVector3(0, -9.81f, 0));

    // Ground
    auto *groundShape = new btStaticPlaneShape(btVector3(0, 1, 0), 0);
    auto *groundMotion = new btDefaultMotionState(
        btTransform(btQuaternion(0, 0, 0, 1), btVector3(0, 0, 0)));
    btRigidBody::btRigidBodyConstructionInfo
        gi(0, groundMotion, groundShape);
    ground = new btRigidBody(gi);
    world->addRigidBody(ground);

    // Falling box
    auto *boxShape = new btBoxShape(btVector3(0.5f, 0.5f, 0.5f));
    auto *boxMotion = new btDefaultMotionState(
        btTransform(btQuaternion(0, 0, 0, 1), btVector3(0, 10, 0)));
    btScalar mass = 1.0f;
    btVector3 inertia = {0, 0, 0};
    boxShape->calculateLocalInertia(mass, inertia);
    btRigidBody::btRigidBodyConstructionInfo
        bi(mass, boxMotion, boxShape, inertia);
    box = new btRigidBody(bi);
    world->addRigidBody(box);

    std::cout << "[Physics] Ready\n";
}

void Physics::Step(float deltaTime)
{
    if (deltaTime > 0.1f)
        deltaTime = 0.1f;
    world->stepSimulation(deltaTime, 10);
}

float Physics::GetBoxX()
{
    btTransform t;
    box->getMotionState()->getWorldTransform(t);
    return t.getOrigin().getX();
}

float Physics::GetBoxY()
{
    btTransform t;
    box->getMotionState()->getWorldTransform(t);
    return t.getOrigin().getY();
}

float Physics::GetBoxZ()
{
    btTransform t;
    box->getMotionState()->getWorldTransform(t);
    return t.getOrigin().getZ();
}

void Physics::Shutdown()
{
    delete world;
}
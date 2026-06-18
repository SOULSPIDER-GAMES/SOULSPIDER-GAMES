# SoulSpiderCore

A next-generation C++ game engine being developed from scratch by **SOULSPIDER GAMES**.

## Vision

SoulSpiderCore aims to become a modern game engine capable of powering large-scale open-world games, advanced physics simulations, AI systems, and high-performance rendering pipelines.

The long-term goal is to build a complete ecosystem including:

* Game Engine
* Level Editor
* Asset Pipeline
* Physics System
* Rendering System
* AI Framework
* Multiplayer Framework

---

## Current Status

### Engine Foundation

* [x] Main Loop
* [x] DirectX 12 Device
* [x] Command Queue
* [x] Swap Chain
* [x] Command Lists
* [x] Triangle Rendering

---

## Planned Architecture

```text
SoulSpiderCore
│
├── Core
│   ├── Application
│   ├── Window
│   └── Timer
│
├── Renderer
│   ├── DirectX12
│   ├── Camera
│   ├── Mesh
│   ├── Material
│   └── Shader
│
├── Physics
│   ├── RigidBody
│   ├── Collision
│   ├── Vehicle System
│   └── Character Controller
│
├── Scene
│   ├── Entity
│   ├── Transform
│   └── World
│
├── Audio
│
├── Networking
│
└── Editor
```

---

## Technology Stack

### Language

* C++17

### Graphics

* DirectX 12

### Physics

* Bullet Physics (Temporary)
* Custom Physics System (Planned)

### Math

* GLM (Temporary)
* Custom Math Library (Planned)

---

## Long-Term Features

### Rendering

* Physically Based Rendering (PBR)
* Cascaded Shadow Maps
* HDR Rendering
* Deferred Rendering
* GPU Culling
* Virtual Texturing

### Physics

* Vehicle Physics
* Character Controller
* Ragdolls
* Destruction System

### AI

* Navigation Meshes
* Behavior Trees
* Crowd Simulation

### World

* Large Open Worlds
* World Streaming
* Procedural Generation

### Multiplayer

* Dedicated Servers
* Replication System
* Prediction & Reconciliation

---

## Milestones

### Version 0.1

* Window
* DX12 Device
* Command Queue
* Blue Screen

### Version 0.2

* Triangle Rendering
* Camera System
* Mesh Loading

### Version 0.3

* Scene System
* Entity System
* Transform System

### Version 0.4

* Physics Integration
* Character Controller

### Version 0.5

* Basic Editor

---

## Team

### SOULSPIDER GAMES

Current Development Areas:

* Engine Architecture
* Physics
* Rendering
* Asset Pipeline

---

## License

Currently Private.

Copyright © SOULSPIDER GAMES.

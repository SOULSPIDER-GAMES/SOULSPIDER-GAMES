#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

enum class SceneObjectType
{
    Empty,
    Mesh,
    Camera,
    DirectionalLight
};

struct Transform
{
    glm::vec3 position{0.0f, 0.0f, 0.0f};
    glm::vec3 rotation{0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f, 1.0f, 1.0f};
};

struct GameObject
{
    std::uint64_t id = 0;
    std::string name;
    SceneObjectType type = SceneObjectType::Empty;
    Transform transform;
    bool active = true;
};

class Scene
{
public:
    Scene();

    GameObject &CreateObject(const std::string &name,
                             SceneObjectType type = SceneObjectType::Empty);
    bool DestroyObject(std::uint64_t id);

    GameObject *FindObject(std::uint64_t id);
    const GameObject *FindObject(std::uint64_t id) const;

    void SelectObject(std::uint64_t id);
    void ClearSelection();
    GameObject *GetSelectedObject();
    const GameObject *GetSelectedObject() const;

    const std::vector<GameObject> &GetObjects() const;
    std::size_t GetObjectCount() const;

private:
    std::vector<GameObject> objects_;
    std::uint64_t nextId_ = 1;
    std::uint64_t selectedId_ = 0;
};

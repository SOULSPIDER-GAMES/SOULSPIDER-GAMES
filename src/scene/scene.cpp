#include "scene.h"

#include <algorithm>

Scene::Scene()
{
    CreateObject("Main Camera", SceneObjectType::Camera);
    CreateObject("Directional Light", SceneObjectType::DirectionalLight);
    CreateObject("Cube", SceneObjectType::Mesh);
    CreateObject("Ground", SceneObjectType::Mesh);
    SelectObject(3);
}

GameObject &Scene::CreateObject(const std::string &name, SceneObjectType type)
{
    GameObject object;
    object.id = nextId_++;
    object.name = name.empty() ? "GameObject" : name;
    object.type = type;

    if (object.name == "Ground")
    {
        object.transform.position = glm::vec3(0.0f, -0.5f, 0.0f);
        object.transform.scale = glm::vec3(200.0f, 1.0f, 200.0f);
    }

    objects_.push_back(object);
    selectedId_ = object.id;
    return objects_.back();
}

bool Scene::DestroyObject(std::uint64_t id)
{
    const auto it = std::find_if(objects_.begin(), objects_.end(),
        [id](const GameObject &object) { return object.id == id; });

    if (it == objects_.end())
        return false;

    objects_.erase(it);
    if (selectedId_ == id)
        selectedId_ = objects_.empty() ? 0 : objects_.back().id;
    return true;
}

GameObject *Scene::FindObject(std::uint64_t id)
{
    for (GameObject &object : objects_)
        if (object.id == id)
            return &object;
    return nullptr;
}

const GameObject *Scene::FindObject(std::uint64_t id) const
{
    for (const GameObject &object : objects_)
        if (object.id == id)
            return &object;
    return nullptr;
}

void Scene::SelectObject(std::uint64_t id)
{
    selectedId_ = FindObject(id) ? id : 0;
}

void Scene::ClearSelection()
{
    selectedId_ = 0;
}

GameObject *Scene::GetSelectedObject()
{
    return FindObject(selectedId_);
}

const GameObject *Scene::GetSelectedObject() const
{
    return FindObject(selectedId_);
}

const std::vector<GameObject> &Scene::GetObjects() const
{
    return objects_;
}

std::size_t Scene::GetObjectCount() const
{
    return objects_.size();
}

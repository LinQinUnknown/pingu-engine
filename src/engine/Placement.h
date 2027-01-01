#pragma once
#include "Model.h"

// A detached preview. Only a confirmed drop transfers its buffers to the scene.
class Placement
{
public:
    bool Begin(const ProjectFiles& files, const std::string& asset, size_t generation, std::string& error);
    void Cancel();
    void Rotate(float wheel);
    void Aim(glm::vec2 cursor, glm::vec2 display, const glm::mat4& view, const glm::mat4& projection,
             const std::vector<Mesh>& meshes, const std::vector<Model>& models,
             const std::vector<Model>& lights, bool snap);
    void Draw(GLuint program);
    bool Active() const { return ready; }
    const std::string& Asset() const { return asset; }
    size_t Generation() const { return generation; }
    const Model& Preview() const { return preview; }
    Model Take();
private:
    Model preview{};
    glm::vec3 lastAxis{0};
    float support = 0;
    std::string asset;
    size_t generation = 0;
    bool ready = false;
};

#include "Culler.h"

void Culler::FrontFaceCulling()
{
	glEnable(GL_CULL_FACE);
	glCullFace(GL_FRONT);
}

void Culler::BackFaceCulling()
{
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
}

// OpenGL clip coordinates satisfy -w <= x,y,z <= w. Extract the six
// inward-facing planes once per view, using GLM's column-major indexing.
Culler::Culler(const glm::mat4& viewProjection)
{
    const auto rows = glm::transpose(viewProjection);
    for (int i = 0; i < 3; ++i)
    {
        planes[2*i] = rows[3] + rows[i];
        planes[2*i+1] = rows[3] - rows[i];
    }
}

bool Culler::Visible(const Mesh& mesh, const glm::mat4& transform) const
{
    if (!mesh.hasBounds) return true;
    const auto toLocal = glm::transpose(transform);
    for (const auto& plane : planes)
    {
        // Test the most positive corner in local space. This handles rotation,
        // mirrored and zero scales without inverting a singular transform.
        const auto p = toLocal * plane;
        const glm::vec3 corner(
            p.x >= 0 ? mesh.boundsMax.x : mesh.boundsMin.x,
            p.y >= 0 ? mesh.boundsMax.y : mesh.boundsMin.y,
            p.z >= 0 ? mesh.boundsMax.z : mesh.boundsMin.z);
        const auto terms = glm::vec3(p) * corner;
        const float margin = 1e-5f * (1 + glm::dot(glm::abs(terms), glm::vec3(1)) + glm::abs(p.w));
        if (glm::dot(p, glm::vec4(corner, 1)) < -margin) return false;
    }
    return true;
}

// Retain the scale-based query for callers using geometry-free proxies.
bool Culler::SphereVisible(glm::vec3 center, glm::vec3 scale) const
{
    scale = glm::abs(scale);
    const float radius = Utils::Get3DObjectLongestSide(scale.x, scale.y, scale.z) * 0.5f;
    for (const auto& p : planes)
        if (glm::dot(p, glm::vec4(center, 1)) < -radius * glm::length(glm::vec3(p)) - 1e-5f)
            return false;
    return true;
}

bool Culler::MeshInFrustum(Camera& camera, Mesh& mesh)
{
    glm::mat4 view, projection;
    camera.UpdateMatrices(view, projection);
    const Culler frustum(projection * view);
    if (!mesh.hasBounds) return frustum.SphereVisible(mesh.position, mesh.scale);
    return frustum.Visible(mesh, Mesh::Transform(mesh.position, mesh.rotation, mesh.scale));
}

bool Culler::ModelInFrustum(Camera& camera, Model& model)
{
    glm::mat4 view, projection;
    camera.UpdateMatrices(view, projection);
    const Culler frustum(projection * view);
    if (model.meshes.empty()) return frustum.SphereVisible(model.position, model.scale);
    const auto transform = Mesh::Transform(model.position, model.rotation, model.scale);
    for (const auto& mesh : model.meshes)
        if (frustum.Visible(mesh, transform)) return true;
    return false;
}

#include "Placement.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace
{
    struct Ray
    {
        glm::vec3 start, direction;
        float distance;
        glm::vec3 normal{0};
        bool hit = false;

        void Test(const Mesh& mesh, const glm::mat4& world)
        {
            if (!mesh.IntersectsBounds(world, start, direction, distance)) return;
            // Double-sided Moller-Trumbore in world space also handles mirrored and scaled parents.
            auto point = [&](size_t i) {
                return glm::vec3(world * glm::vec4(mesh.vertices[mesh.indices[i]].coords, 1));
            };
            for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
            {
                const auto a = point(i);
                const auto ab = point(i+1) - a, ac = point(i+2) - a;
                const auto p = glm::cross(direction, ac);
                const float det = glm::dot(ab, p);
                if (std::abs(det) < 1e-8f) continue;
                const auto offset = start - a;
                const float u = glm::dot(offset, p) / det;
                if (u < 0 || u > 1) continue;
                const auto q = glm::cross(offset, ab);
                const float v = glm::dot(direction, q) / det;
                if (v < 0 || u + v > 1) continue;
                const float t = glm::dot(ac, q) / det;
                if (t <= 0 || t >= distance) continue;
                distance = t;
                normal = glm::normalize(glm::cross(ab, ac));
                if (glm::dot(normal, direction) > 0) normal = -normal;
                hit = true;
            }
        }
    };
}

bool Placement::Begin(const ProjectFiles& files, const std::string& path, size_t revision, std::string& error)
{
    Cancel();
    lastAxis = glm::vec3(0);
    asset = path;
    generation = revision;
    ProjectFiles::Path file;
    if (!files.Resolve(std::filesystem::u8path(asset), file, error) ||
        ProjectFiles::Kind(file) != AssetKind::Geometry) return false;
    preview.position = preview.rotation = glm::vec3(0);
    preview.scale = glm::vec3(1);
    preview.color = glm::vec3(.3f, .95f, .85f);
    ready = preview.SetAsset(AssetKind::Geometry, file, error);
    return ready;
}

void Placement::Cancel()
{
    if (ready) preview.DeleteBuffers();
    preview = Model{};
    ready = false;
    asset.clear();
}

Model Placement::Take()
{
    preview.color = glm::vec3(1);
    ready = false;
    asset.clear();
    return std::exchange(preview, Model{});
}

void Placement::Rotate(float wheel)
{
    preview.rotation.y = std::fmod(preview.rotation.y + wheel * 15.f, 360.f);
}

void Placement::Aim(glm::vec2 cursor, glm::vec2 display, const glm::mat4& view, const glm::mat4& projection,
                    const std::vector<Mesh>& meshes, const std::vector<Model>& models,
                    const std::vector<Model>& lights, bool snap)
{
    // GLFW and ImGui positions are logical pixels, including on high DPI monitors.
    const glm::vec2 ndc(2 * cursor.x / display.x - 1, 1 - 2 * cursor.y / display.y);
    const auto unproject = glm::inverse(projection * view);
    auto point = [&](float z) {
        const auto p = unproject * glm::vec4(ndc, z, 1);
        return glm::vec3(p) / p.w;
    };
    const auto start = point(-1);
    const auto segment = point(1) - start;
    Ray ray{start, glm::normalize(segment), glm::length(segment)};
    for (const auto& mesh : meshes)
        if (mesh.visible) ray.Test(mesh, Mesh::Transform(mesh.position, mesh.rotation, mesh.scale));
    for (const auto* group : {&models, &lights})
        for (const auto& model : *group)
        {
            if (!model.alive || !model.visible || !model.ancestorsVisible) continue;
            const auto matrix = model.TransformMatrix();
            for (const auto& mesh : model.meshes) ray.Test(mesh, matrix);
        }

    if (!ray.hit)
    {
        // Ground one unit below the demo camera. Horizon and sky use a view-facing plane.
        const float ground = std::abs(ray.direction.y) > 1e-6f ? (-1.f-start.y) / ray.direction.y : -1.f;
        if (ground > 0 && ground < ray.distance)
        {
            ray.distance = ground;
            ray.normal = {0,1,0};
        }
        else
        {
            const auto front = glm::vec3(glm::inverse(view)[2]);
            ray.distance = (std::min)(ray.distance * .8f, -5.f / glm::dot(front, ray.direction));
            ray.normal = front;
        }
    }
    auto contact = start + ray.direction * ray.distance;
    if (snap)
    {
        const auto grid = glm::round(contact * 2.f) * .5f;
        contact = grid - ray.normal * glm::dot(grid - contact, ray.normal);
    }
    const auto rotation = glm::mat3(Mesh::Transform(glm::vec3(0), preview.rotation, glm::vec3(1)));
    const auto axis = glm::transpose(rotation) * ray.normal;
    if (axis != lastAxis)
    {
        support = (std::numeric_limits<float>::max)();
        for (const auto& mesh : preview.meshes)
            for (const auto& vertex : mesh.vertices)
                support = (std::min)(support, glm::dot(vertex.coords, axis));
        lastAxis = axis;
    }
    preview.position = contact - ray.normal * support;
}

void Placement::Draw(GLuint program)
{
    if (!ready) return;
    const auto blending = glIsEnabled(GL_BLEND);
    GLboolean depth;
    GLfloat blendColor[4];
    GLint src, dst, srcAlpha, dstAlpha, previous;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depth);
    glGetFloatv(GL_BLEND_COLOR, blendColor);
    glGetIntegerv(GL_BLEND_SRC_RGB, &src);
    glGetIntegerv(GL_BLEND_DST_RGB, &dst);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glUseProgram(program);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendColor(0,0,0,.48f);
    glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
    preview.Draw(program);
    glBlendFuncSeparate(src, dst, srcAlpha, dstAlpha);
    glBlendColor(blendColor[0], blendColor[1], blendColor[2], blendColor[3]);
    if (!blending) glDisable(GL_BLEND);
    glDepthMask(depth);
    glUseProgram(previous);
}

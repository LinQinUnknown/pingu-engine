#include "XMLParser.h"
#include <algorithm>
#include <cmath>

namespace
{
    bool reject(std::string& error, const char* message)
    {
        error = message;
        return false;
    }

    bool closeMatrix(const glm::mat4& a, const glm::mat4& b)
    {
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                if (!std::isfinite(a[i][j]) || !std::isfinite(b[i][j]) ||
                    std::abs(a[i][j] - b[i][j]) > 1e-4f * (1.f + std::abs(b[i][j]))) return false;
        return true;
    }

    // Invert the exact T * Rx * Ry * Rz * S convention in Mesh::Transform.
    bool decompose(const glm::mat4& m, LocalTransform& pose)
    {
        pose.position = glm::vec3(m[3]);
        glm::mat3 r(m);
        for (int i = 0; i < 3; ++i)
        {
            pose.scale[i] = glm::length(r[i]);
            if (!(pose.scale[i] > 1e-7f)) return false;
            r[i] /= pose.scale[i];
        }
        if (glm::determinant(r) < 0)
        {
            pose.scale.x *= -1;
            r[0] = -r[0];
        }
        const float cy = std::hypot(r[0][0], r[1][0]);
        float x, y = std::atan2(r[2][0], cy), z = 0;
        if (cy > 1e-6f)
        {
            x = std::atan2(-r[2][1], r[2][2]);
            z = std::atan2(-r[1][0], r[0][0]);
        }
        else x = std::atan2(r[1][2], r[1][1]);
        pose.rotation = glm::degrees(glm::vec3(x, y, z));
        return closeMatrix(Mesh::Transform(pose.position, pose.rotation, pose.scale), m);
    }
}

const GameObject* XmlParser::Find(const std::string& id) const
{
    for (const auto& node : nodes)
        if (node.id == id) return &node;
    return nullptr;
}

size_t XmlParser::BranchSize(const GameObject& node) const
{
    size_t size = 1;
    for (auto child : node.children) size += BranchSize(nodes[child]);
    return size;
}

bool XmlParser::CanMove(const std::string& id, const std::string& parent,
                        LocalTransform& result, std::string& error) const
{
    const auto* source = Find(id);
    const auto* target = Find(parent);
    if (!source || (!parent.empty() && !target)) return reject(error, "Object no longer exists.");
    size_t depth = 0;
    for (auto* p = target; p; p = p->parent ? &nodes[*p->parent] : nullptr)
    {
        if (p == source) return reject(error, "Cannot move an object into its own branch.");
        ++depth;
    }
    const auto basis = target ? target->world : glm::mat4(1);
    if (std::abs(glm::determinant(basis)) < 1e-8f)
        return reject(error, "Cannot move under a singular transform.");
    if (!decompose(glm::inverse(basis) * source->world, result))
        return reject(error, "Move would require shear or a degenerate scale.");

    // Check the whole subtree before changing any links, including deep chains.
    auto verify = [&](auto& visit, const GameObject& node, const glm::mat4& world, size_t level) -> bool {
        if (level >= 256 || !closeMatrix(world, node.world)) return false;
        for (auto i : node.children)
        {
            const auto& t = nodes[i].local;
            if (!visit(visit, nodes[i], world * Mesh::Transform(t.position, t.rotation, t.scale), level + 1))
                return false;
        }
        return true;
    };
    const auto world = basis * Mesh::Transform(result.position, result.rotation, result.scale);
    return verify(verify, *source, world, depth) ||
           reject(error, "Move exceeds the depth limit or cannot preserve world transforms.");
}

bool XmlParser::Apply(const SceneEdit& edit, std::vector<Model>& lights, std::vector<Model>& objects,
                      ScriptingSystem& scripts, ScriptingSystem::Frame& frame, std::string& error)
{
    error.clear();
    const auto* source = Find(edit.id);
    if (!source || edit.generation != generation) return reject(error, "Scene changed. Try again.");
    const size_t index = static_cast<size_t>(source - nodes.data());
    auto& node = nodes[index];
    auto view = [&](const GameObject& n) -> Model& {
        return (n.light ? lights : n.renderer ? objects : groups).at(n.slot);
    };
    if (edit.kind == SceneEdit::Kind::Visibility)
    {
        view(node).visible = edit.visible;
        Sync(lights, objects);
        return true;
    }

    std::vector<size_t> roots;
    for (size_t i = 0; i < nodes.size(); ++i)
        if (!nodes[i].parent) roots.push_back(i);
    auto& siblings = node.parent ? nodes[*node.parent].children : roots;
    if (edit.kind == SceneEdit::Kind::Move)
    {
        LocalTransform pose;
        if (!CanMove(edit.id, edit.parent, pose, error)) return false;
        const auto* target = Find(edit.parent);
        siblings.erase(std::find(siblings.begin(), siblings.end(), index));
        node.parent.reset();
        if (target) node.parent = static_cast<size_t>(target - nodes.data());
        (node.parent ? nodes[*node.parent].children : roots).push_back(index);
        node.local = pose;
        view(node).rotation = pose.rotation;
        view(node).scale = pose.scale;
    }
    else
    {
        siblings.erase(std::find(siblings.begin(), siblings.end(), index));
        // Preorder keeps descendants contiguous. Retire from leaves to root.
        for (size_t end = index + BranchSize(node); end > index; )
        {
            const auto& dead = nodes[--end];
            scripts.Detach(dead.Kind(), static_cast<int>(dead.slot + 1), frame);
            attachments.erase(std::remove_if(attachments.begin(), attachments.end(),
                [&](const auto& a) { return a.id == dead.id; }), attachments.end());
            auto& model = view(dead);
            model.DeleteBuffers();
            // The texture cache may be shared. Leave texture cleanup to World::End.
            model.alive = model.visible = false;
        }
    }

    // Rebuild preorder and adjacency indices. Gameplay slots never move or get reused.
    std::vector<GameObject> ordered;
    ordered.reserve(nodes.size());
    auto append = [&](auto& visit, size_t old, std::optional<size_t> parent) -> void {
        const auto next = ordered.size();
        auto children = std::move(nodes[old].children);
        ordered.push_back(std::move(nodes[old]));
        ordered.back().children.clear();
        ordered.back().parent = parent;
        if (parent) ordered[*parent].children.push_back(next);
        for (auto child : children) visit(visit, child, next);
    };
    for (auto root : roots) append(append, root, std::nullopt);
    nodes.swap(ordered);
    Sync(lights, objects);
    return true;
}

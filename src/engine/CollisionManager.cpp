#include "CollisionManager.h"
#include <cstddef>

namespace
{
	// Preserve the existing one-sided separation rule and bounding-sphere approximation.
	void Separate(glm::vec3& position, const glm::vec3& otherPosition, float distanceToSeparate)
	{
		const glm::vec3 displacement = position - otherPosition;
		const float distance = glm::length(displacement);
		if (distance >= distanceToSeparate)
			return;

		// Coincident centers have no unique separation direction.
		const glm::vec3 direction = distance > 0.0f
			? displacement / distance
			: glm::vec3(1.0f, 0.0f, 0.0f);
		position = otherPosition + direction * distanceToSeparate;
	}

	float Radius(const glm::vec3& scale)
	{
		return Utils::Get3DObjectLongestSide(scale.x, scale.y, scale.z) / 2.0f;
	}
}

void CollisionManager::Uncollide(std::vector<Mesh>& meshObjects, std::vector<Model>& modelObjects)
{
	UncollideMeshToMesh(meshObjects);
	UncollideModelToModel(modelObjects);
	UncollideMeshToModel(meshObjects, modelObjects);
	UncollideModelToMesh(modelObjects, meshObjects);
}

void CollisionManager::UncollideMeshToMesh(std::vector<Mesh>& meshObjects)
{
	for (std::size_t i = 0; i < meshObjects.size(); ++i)
		for (std::size_t j = i + 1; j < meshObjects.size(); ++j)
			Separate(meshObjects[i].position, meshObjects[j].position,
				Radius(meshObjects[i].scale) + Radius(meshObjects[j].scale));
}

void CollisionManager::UncollideModelToModel(std::vector<Model>& modelObjects)
{
	for (std::size_t i = 0; i < modelObjects.size(); ++i)
		for (std::size_t j = i + 1; j < modelObjects.size(); ++j)
		{
			auto& a = modelObjects[i];
			const auto& b = modelObjects[j];
			// Separating a parent from its own child would move both every frame.
			if (!a.alive || !b.alive || a.ContainsDescendant(b) || b.ContainsDescendant(a)) continue;
			Separate(a.position, b.position, Radius(a.WorldScale()) + Radius(b.WorldScale()));
		}
}

void CollisionManager::UncollideMeshToModel(std::vector<Mesh>& meshObjects, std::vector<Model>& modelObjects)
{
	for (Mesh& mesh : meshObjects)
		for (const Model& model : modelObjects)
			if (model.alive) Separate(mesh.position, model.position, Radius(mesh.scale) + Radius(model.WorldScale()));
}

void CollisionManager::UncollideModelToMesh(std::vector<Model>& modelObjects, std::vector<Mesh>& meshObjects)
{
	for (Model& model : modelObjects)
		for (const Mesh& mesh : meshObjects)
			if (model.alive) Separate(model.position, mesh.position, Radius(model.WorldScale()) + Radius(mesh.scale));
}

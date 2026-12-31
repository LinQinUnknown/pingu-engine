#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Camera.h"
#include "Mesh.h"
#include "Model.h"

class Culler
{
	public:
		static void FrontFaceCulling();
		static void BackFaceCulling();
		static bool MeshInFrustum(Camera& camera, Mesh& mesh);
		static bool ModelInFrustum(Camera& camera, Model& model);

        explicit Culler(const glm::mat4& viewProjection);
        bool Visible(const Mesh& mesh, const glm::mat4& transform) const;

    private:
        bool SphereVisible(glm::vec3 center, glm::vec3 scale) const;
        glm::vec4 planes[6];
};

#pragma once
#include <glad/glad.h>
#include "InputManager.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/rotate_vector.hpp>
#include <glm/gtx/vector_angle.hpp>

#include "Engine.h"
#include "Shader.h"

class Camera
{
	public:
		void Init(GLuint width, GLuint height, glm::vec3 position, float FOVdeg, float nearPlane, float farPlane);
		void UpdateMatrices(glm::mat4& view, glm::mat4& projection);
		void TreatInputs(const InputSnapshot& input, double deltaTime);

		glm::vec3 position;
		glm::vec3 forward = glm::vec3(0.0f, 0.0f, -1.0f); // Variable for the forward vector
		glm::vec3 right; // Variable for the right vector
		const glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f); // Constant for (0, 1, 0)
		float fovY;
		float nearPlane, farPlane;

		// UNIFORMS
		GLuint viewLoc, projectionLoc;
	private:
        float sensitivity = 0.1f; // Degrees per logical cursor unit
};

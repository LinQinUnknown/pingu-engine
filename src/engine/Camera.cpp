#include "Camera.h"
#include <algorithm>
#include <cmath>

void Camera::Init(GLuint, GLuint, glm::vec3 position, float fovY, float nearPlane, float farPlane)
{
    this->position = position;
    right = glm::normalize(glm::cross(forward, up));
    this->fovY = fovY;
    this->nearPlane = nearPlane;
    this->farPlane = farPlane;
}

void Camera::TreatInputs(const InputSnapshot& input, double deltaTime)
{
    right = glm::normalize(glm::cross(forward, up));
    if (!input.Down("look")) return;

    // Mouse deltas already integrate movement over the frame.
    const float pitch = glm::degrees(std::asin((std::clamp)(forward.y, -1.f, 1.f)));
    const float next = (std::clamp)(pitch - sensitivity * float(input.dy), -85.f, 85.f);
    forward = glm::rotate(forward, glm::radians(next - pitch), right);
    forward = glm::normalize(glm::rotate(forward, glm::radians(-sensitivity * float(input.dx)), up));
    right = glm::normalize(glm::cross(forward, up));
    const float step = float(deltaTime) * (input.Down("fast") ? 10.f : 2.5f);
    position += step * (float(input.Axis("back", "forward")) * forward +
                        float(input.Axis("left", "right")) * right +
                        float(input.Axis("descend", "rise")) * up);
}

void Camera::UpdateMatrices(glm::mat4& view, glm::mat4& projection)
{
	view = glm::mat4(1.0f); // Create view matrix as identity matrix
	projection = glm::mat4(1.0f); // Create projection matrix as identity matrix

	// Compute view matrix based on camera rotation
	view = glm::lookAt(position, position + forward, up);
	// Compute the projection matrix based on perspective
	projection = glm::perspective(glm::radians(fovY), Engine::aspectRatio, nearPlane, farPlane);
}

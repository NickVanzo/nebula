#include "camera.h"

void Camera::update()
{
    glm::mat4 cameraRotation = getRotationMatrix();
    positions += glm::vec3(cameraRotation * glm::vec4(velocity * 0.5f, 0.f));
}

void Camera::processGLFWEvent(GLFWwindow* window)
{
    velocity.z = glfwGetKey(window, GLFW_KEY_S) - glfwGetKey(window, GLFW_KEY_W);
    velocity.x = glfwGetKey(window, GLFW_KEY_D) - glfwGetKey(window, GLFW_KEY_A);

    double xposTmp, yposTmp;
    glfwGetCursorPos(window, &xposTmp, &yposTmp);

    if(xpos != xposTmp || yposTmp != ypos) {
        yaw += (float)(xposTmp - xpos) / 200.f;
        pitch -= (float)(yposTmp - ypos) / 200.f;

        xpos = xposTmp;
        ypos = yposTmp;
    }
}

glm::mat4 Camera::getViewMatrix()
{
    // to create a correct model view, we need to move the world in opposite
    // direction to the camera
    //  so we will create the camera model matrix and invert
    glm::mat4 cameraTranslation = glm::translate(glm::mat4(1.f), positions);
    glm::mat4 cameraRotation = getRotationMatrix();
    return glm::inverse(cameraTranslation * cameraRotation);
}

glm::mat4 Camera::getRotationMatrix()
{
    // fairly typical FPS style camera. we join the pitch and yaw rotations into
    // the final rotation matrix

    glm::quat pitchRotation = glm::angleAxis(pitch, glm::vec3 { 1.f, 0.f, 0.f });
    glm::quat yawRotation = glm::angleAxis(yaw, glm::vec3 { 0.f, -1.f, 0.f });

    return glm::toMat4(yawRotation) * glm::toMat4(pitchRotation);
}

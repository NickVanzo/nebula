#include <glm/geometric.hpp>
#include <glm/glm.hpp>

struct Plane
{
    // unit vector
    glm::vec3 normal = { 0.f, 1.f, 0.f };

    // distance from origin to the nearest point in the plane
    float     distance = 0.f;             

    Plane() = default;
    Plane(const glm::vec3& point, const glm::vec3& planeNormal): normal(glm::normalize(planeNormal)), distance(glm::dot(normal, point)) {}
};
    
#pragma once
#include <glm/glm.hpp>
#include <vector>

class BoundingBox {
public:
  BoundingBox(const glm::vec3 &minimum, const glm::vec3 &maximum)
      : min(minimum), max(maximum) {}

  void Transform(glm::mat4 t) {
    std::vector<glm::vec4> points = GetFullBox();
   
    glm::vec3 newMin(t * points.front());
    glm::vec3 newMax(t * points.front());

    for (const glm::vec4 &p : points) {
      newMin = glm::min(glm::vec3(t * p), newMin);
      newMax = glm::max(glm::vec3(t * p), newMax);
    }

    min = newMin;
    max = newMax;
  }

  std::vector<glm::vec4> GetFullBox() {
    std::vector<glm::vec4> points = {};

    points.push_back(glm::vec4(min, 1.0));
    points.push_back(glm::vec4(max.x, min.y, min.z, 1.0));
    points.push_back(glm::vec4(min.x, max.y, min.z, 1.0));
    points.push_back(glm::vec4(min.x, min.y, max.z, 1.0));

    points.push_back(glm::vec4(max, 1.0));
    points.push_back(glm::vec4(min.x, max.y, max.z, 1.0));
    points.push_back(glm::vec4(max.x, min.y, max.z, 1.0));
    points.push_back(glm::vec4(max.x, max.y, min.z, 1.0));

    return points;
  }

private:
  glm::vec3 min;
  glm::vec3 max;
};
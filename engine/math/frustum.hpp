#pragma once
#include "boundingBox.hpp"
#include "plane.hpp"

struct Frustum {
  Plane topFace;
  Plane bottomFace;

  Plane rightFace;
  Plane leftFace;

  Plane farFace;
  Plane nearFace;

  bool Intersects(BoundingBox inBoundingBox) {
    std::vector<glm::vec4> box = inBoundingBox.GetFullBox();
    std::vector<Plane> planes = {topFace,  bottomFace, rightFace,
                                 leftFace, farFace,    nearFace};

    // signed distance
    for (const Plane &p : planes) {
      bool isInsidePlane = false;

      for (const glm::vec4 &corner : box) {
        if(isInsidePlane) break;

        if (glm::dot(glm::vec3(corner), p.normal) - p.distance >= 0)
          isInsidePlane = true;
      }

      if(!isInsidePlane) return false; // if all the corners are still outside of one plane, the box is outside of frustum
    }

    return true;
  }
};

// Malla sencilla hecha por código, sin motor: la usan el equipo que se lleva puesto y la ropa de los enemigos.
#pragma once

#include <vector>

namespace forge {

struct ModelPoint {
    double x = 0, y = 0, z = 0;
};

struct ModelMesh {
    std::vector<ModelPoint> vertices;
    std::vector<ModelPoint> normals;
    std::vector<double> wear;    // 0 hueco oscuro … 1 canto gastado y brillante
    std::vector<int> triangles;  // De tres en tres; (b-a)×(c-a) apunta hacia fuera
};

} // namespace forge

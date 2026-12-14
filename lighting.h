#pragma once

#include "geometry.h"

#include <QRgb>

// Лаба 9 — Егор — параметры точечного света в мировых координатах.
struct Light {
    geometry::Point position{4.0, 4.0, 6.0};
    double ambient = 0.2;
    double diffuse = 1.0;
};

namespace lighting {

// Лаба 9 — Егор — интенсивность и цвет вершины для закраски Гуро.
double lambertFactor(const geometry::Point& n, const geometry::Point& p, const Light& light);
QRgb lambertColor(const geometry::Point& n, const geometry::Point& p, const Light& light, QRgb base);

// Три тона из лекции 11, слайд 43: 0.3, 1.0 и 1.3 цвета материала.
QRgb toonColor(const geometry::Point& n, const geometry::Point& p,
               const Light& light, QRgb base);

} // namespace lighting

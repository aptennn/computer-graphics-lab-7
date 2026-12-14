#include "lighting.h"

#include <algorithm>
#include <cmath>

namespace lighting {
namespace {

// Лаба 9 — Егор — единичное направление для скалярного произведения.
geometry::Point normalized(const geometry::Point& v) {
    const double length = std::hypot(v.x, v.y, v.z);
    if (length == 0.0 || !std::isfinite(length)) return {};
    return {v.x / length, v.y / length, v.z / length};
}

} // namespace

// Лаба 9 — Егор — рассеянный свет Ламберта (лекция 11, слайды 23–24).
double lambertFactor(const geometry::Point& n, const geometry::Point& p, const Light& light) {
    const auto normal = normalized(n);
    const auto direction = normalized({light.position.x - p.x, light.position.y - p.y,
                                       light.position.z - p.z});
    const double cosine = normal.x * direction.x + normal.y * direction.y + normal.z * direction.z;
    return std::clamp(light.ambient + light.diffuse * std::clamp(cosine, 0.0, 1.0), 0.0, 1.0);
}

// Лаба 9 — Егор — цвет вершины перед интерполяцией Гуро (лекция 11, слайд 48).
QRgb lambertColor(const geometry::Point& n, const geometry::Point& p, const Light& light, QRgb base) {
    const double intensity = lambertFactor(n, p, light);
    return qRgba(static_cast<int>(std::lround(qRed(base) * intensity)),
                 static_cast<int>(std::lround(qGreen(base) * intensity)),
                 static_cast<int>(std::lround(qBlue(base) * intensity)), qAlpha(base));
}

// Лекция 11, слайд 43: пороги применяются к освещённости, затем
// выбирается цвет материала. При стандартном свете diff = 0.2 + max(N·L, 0).
QRgb toonColor(const geometry::Point& n, const geometry::Point& p,
               const Light& light, QRgb base) {
    // Ограничение diff сверху единицей не меняет выбор порогов 0.4 и 0.7.
    const double diff = lambertFactor(n, p, light);
    const double tone = diff < 0.4 ? 0.3 : (diff < 0.7 ? 1.0 : 1.3);
    const auto channel = [tone](int value) {
        return static_cast<int>(std::lround(std::clamp(value * tone, 0.0, 255.0)));
    };
    return qRgba(channel(qRed(base)), channel(qGreen(base)), channel(qBlue(base)), qAlpha(base));
}

} // namespace lighting

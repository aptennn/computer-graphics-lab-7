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

//Лилия: туншейдинг
QRgb toonColor(const geometry::Point& n, const geometry::Point& p,
               const Light& light, QRgb base, int toonLevels) {
    if (toonLevels < 1) toonLevels = 1;
    const auto normal = normalized(n);
    const auto direction = normalized({light.position.x - p.x,
                                       light.position.y - p.y,
                                       light.position.z - p.z});
    double cosine = normal.x * direction.x + normal.y * direction.y + normal.z * direction.z;
    cosine = std::clamp(cosine, 0.0, 1.0);
    const int level = std::min(toonLevels - 1,
                               static_cast<int>(std::floor(cosine * toonLevels)));
    const double step = static_cast<double>(level) / static_cast<double>(toonLevels);
    const double intensity = std::clamp(light.ambient + light.diffuse * step, 0.0, 1.0);
    return qRgba(static_cast<int>(std::lround(qRed(base) * intensity)),
                 static_cast<int>(std::lround(qGreen(base) * intensity)),
                 static_cast<int>(std::lround(qBlue(base) * intensity)), qAlpha(base));
}

} // namespace lighting

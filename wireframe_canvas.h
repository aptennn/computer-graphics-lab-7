#pragma once

#include <QWidget>

#include "geometry.h"
#include "projection.h"
#include "zbuffer_renderer.h"
#include "texture.h"
#include <optional>
#include <vector>

// Холст рисует модель только в своей области, отдельно от панели управления.
class WireframeCanvas : public QWidget {
public:
    enum class RotationGuide { Hidden, CoordinateAxis, ArbitraryLine };
    explicit WireframeCanvas(const geometry::Polyhedron& model,
                             const double& edgeLength, QWidget* parent = nullptr);
    void setProjectionType(geometry::ProjectionType type);
    void setOrbitCamera(bool enabled, double azimuthRad, double elevationRad);
    void setCameraDistance(double distanceInEdges);
    void setAutoFit(bool enabled) { autoFit_ = enabled; update(); }
    // Егор, лабораторная №8: общий буфер глубины для основной и дополнительных моделей.
    void setFilledMode(bool enabled) { filledMode_ = enabled; update(); }
    void setAdditionalModels(std::vector<geometry::Polyhedron> models) {
        additionalModels_ = std::move(models); update();
    }
    void setRotationGuide(RotationGuide guide, int coordinateAxis, bool throughCenter,
                          const geometry::Point& a, const geometry::Point& b);
    void setCullBackfaces(bool enabled) { cullBackfaces_ = enabled; update(); }
    void setViewDirection(const geometry::Point& direction);
    // Лилия: режим закраски и параметры.
    void setShadingMode(geometry::ShadingMode mode) { shadingMode_ = mode; update(); }
    void setToonLevels(int levels) { toonLevels_ = std::max(1, levels); update(); }
    void setLight(const Light& light) { light_ = light; update(); }
    // Лаба 9 — Михаил — текстура для режима Texture и цвет объекта.
    void setTexture(const geometry::Texture& texture) { texture_ = texture; update(); }
    void setObjectColor(QRgb color) { objectColor_ = color; update(); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    const geometry::Polyhedron& model_;
    const double& edgeLength_;
    geometry::ProjectionType projectionType_ = geometry::ProjectionType::Axonometric;
    double cameraDistanceInEdges_ = 6.0;
    bool autoFit_ = false;
    bool filledMode_ = false;
    std::vector<geometry::Polyhedron> additionalModels_;
    RotationGuide rotationGuide_ = RotationGuide::Hidden;
    int coordinateAxis_ = 0;
    bool throughCenter_ = false;
    geometry::Point lineA_;
    geometry::Point lineB_{1, 1, 1};
    geometry::ProjectionView projectionView() const;

    bool orbitEnabled_ = false;
    double orbitAzimuthRad_ = 0.0;
    double orbitElevationRad_ = 0.0;
    bool cullBackfaces_ = false;
    std::optional<geometry::Mat4> axonometricView_;
    geometry::ShadingMode shadingMode_ = geometry::ShadingMode::Flat;
    int toonLevels_ = 4;
    Light light_{};
    geometry::Texture texture_;
    QRgb objectColor_ = qRgb(66, 133, 194);
};

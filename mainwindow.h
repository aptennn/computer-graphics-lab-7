#pragma once

#include <QMainWindow>
#include <array>
#include <optional>

#include "geometry.h"
#include "texture.h"

class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QLineEdit;
class QSpinBox;
class WireframeCanvas;

// главное окно — управление моделью и её аффинными преобразованиями.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    bool loadObjFile(const QString& path);
    bool saveObjFile(const QString& path);

private slots:
    void rebuildModel();     
    void applyTranslate();
    void applyRotate();
    void applyRotateAroundLine();
    void applyScale();
    void applyScaleAroundCenter();
    void applyReflect();
    void resetModel();
    void buildRevolution();
    void applyViewDirection();

private:
    void updateRotationGuide(int preferredMode = -1);
    void updateOverlapDemo();
    // Модель
    geometry::Polyhedron model_;
    std::optional<geometry::Polyhedron> importedModel_;
    double edgeLength_ = 2.0;

    // Виджеты
    WireframeCanvas* canvas_ = nullptr;
    QComboBox* solidBox_ = nullptr;
    QDoubleSpinBox* edgeBox_ = nullptr;
    QLabel* objStatus_ = nullptr;
    QComboBox* renderModeBox_ = nullptr;
    QCheckBox* overlapDemoBox_ = nullptr;

    // Лаба 9 — Михаил — освещение, цвет и текстура.
    std::array<QDoubleSpinBox*, 3> lightPos_{};
    QDoubleSpinBox* ambient_ = nullptr;
    QDoubleSpinBox* diffuse_ = nullptr;
    QSpinBox* toonLevelsBox_ = nullptr;
    QPushButton* objectColorButton_ = nullptr;
    QComboBox* textureBox_ = nullptr;
    QRgb objectColor_ = qRgb(66, 133, 194);
    geometry::Texture texture_;

    QDoubleSpinBox* tx_ = nullptr; QDoubleSpinBox* ty_ = nullptr; QDoubleSpinBox* tz_ = nullptr;

    QDoubleSpinBox* rotAngle_ = nullptr;
    QComboBox* rotAxis_ = nullptr;
    QComboBox* rotMode_ = nullptr;

    std::array<QDoubleSpinBox*, 3> lineA_{};
    std::array<QDoubleSpinBox*, 3> lineB_{};
    QDoubleSpinBox* lineAngle_ = nullptr;
    QLabel* lineError_ = nullptr;

    QComboBox* projectionBox_ = nullptr;
    QDoubleSpinBox* cameraDistance_ = nullptr;
    QComboBox* rotationGuideBox_ = nullptr;

    QDoubleSpinBox* sx_ = nullptr; QDoubleSpinBox* sy_ = nullptr; QDoubleSpinBox* sz_ = nullptr;

    QComboBox* reflectPlane_ = nullptr;

    // Фигура вращения
    QLineEdit* revolutionPoints_ = nullptr;
    QComboBox* revolutionAxis_ = nullptr;
    QDoubleSpinBox* revolutionSegments_ = nullptr;
    QLabel* revolutionStatus_ = nullptr;

        // Отсечение нелицевых граней
    QCheckBox* cullCheckBox_ = nullptr;
    QDoubleSpinBox* viewDirX_ = nullptr;
    QDoubleSpinBox* viewDirY_ = nullptr;
    QDoubleSpinBox* viewDirZ_ = nullptr;
    QPushButton* applyViewDirBtn_ = nullptr;
};

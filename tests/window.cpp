#include "mainwindow.h"
#include "wireframe_canvas.h"

#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QImage>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QFile>

#include <iostream>
#include <set>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Widget>
Widget* child(QWidget& parent, const char* name) {
    auto* widget = parent.findChild<Widget*>(name);
    require(widget != nullptr, name);
    return widget;
}

QImage render(QWidget& widget) {
    QApplication::processEvents();
    QImage image(widget.size(), QImage::Format_RGB32);
    image.fill(Qt::magenta);
    widget.render(&image);
    return image;
}

QImage modelImage(QWidget& canvas) {
    return render(canvas).copy(0, 0, canvas.width(), canvas.height() - 40);
}

QImage guideMask(QWidget& canvas, bool orange) {
    auto image = modelImage(canvas);
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const auto color = image.pixelColor(x, y);
            const bool match = orange ? color.red() > 120 && color.green() > 40 &&
                color.green() < 160 && color.blue() < 80 : color.blue() > 120 &&
                color.red() < 100 && color.green() < 160;
            image.setPixelColor(x, y, match ? Qt::black : Qt::white);
        }
    }
    return image;
}

int guidePixels(const QImage& mask) {
    int count = 0;
    for (int y = 0; y < mask.height(); ++y)
        for (int x = 0; x < mask.width(); ++x)
            if (mask.pixelColor(x, y) == Qt::black) ++count;
    return count;
}

int maskDifference(const QImage& first, const QImage& second) {
    int count = 0;
    for (int y = 0; y < first.height(); ++y)
        for (int x = 0; x < first.width(); ++x)
            if (first.pixel(x, y) != second.pixel(x, y)) ++count;
    return count;
}

void checkBounds(QWidget& canvas) {
    const auto image = modelImage(canvas);
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y).lightness() < 180) {
                require(x >= 24 && x < canvas.width() - 24 &&
                        y >= 24 && y < canvas.height() - 48, "Wireframe crossed canvas margins");
                ++count;
            }
        }
    }
    require(count > 10, "Wireframe is not visible");
}

void invoke(MainWindow& window, const char* method) {
    require(QMetaObject::invokeMethod(&window, method, Qt::DirectConnection), method);
}
} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    try {
        MainWindow window;
        window.show();
        auto* canvas = child<QWidget>(window, "wireframeCanvas");
        auto* solid = child<QComboBox>(window, "solidBox");
        auto* projection = child<QComboBox>(window, "projectionBox");
        auto* camera = child<QDoubleSpinBox>(window, "cameraDistance");
        auto* guide = child<QComboBox>(window, "rotationGuideBox");
        guide->setCurrentIndex(0);
        auto* scroll = window.findChild<QScrollArea*>();
        require(scroll != nullptr, "Missing scroll panel");
        for (QSize size : {QSize(700, 420), QSize(1000, 640), QSize(1400, 900)}) {
            window.resize(size);
            QApplication::processEvents();
            require(!canvas->geometry().intersects(scroll->geometry()), "Canvas overlaps controls");
            for (int i = 0; i < 5; ++i) {
                solid->setCurrentIndex(i);
                invoke(window, "rebuildModel");
                for (int p = 0; p < 2; ++p) {
                    projection->setCurrentIndex(p);
                    checkBounds(*canvas);
                }
            }
        }
        window.resize(1000, 640);
        solid->setCurrentIndex(1);
        invoke(window, "rebuildModel");
        projection->setCurrentIndex(0);
        const auto axonometric = modelImage(*canvas);
        require(!camera->isEnabled(), "Camera controls enabled in axonometry");
        projection->setCurrentIndex(1);
        require(camera->isEnabled(), "Camera controls disabled in perspective");
        const auto perspective = modelImage(*canvas);
        require(perspective != axonometric, "Projection switch did not change the model image");
        camera->setValue(3);
        require(modelImage(*canvas) != perspective, "Camera distance has no effect");
        projection->setCurrentIndex(0);
        require(modelImage(*canvas) == axonometric, "Projection switch changed model coordinates");
        auto* edgeLength = child<QDoubleSpinBox>(window, "edgeLength");
        edgeLength->setValue(3);
        require(modelImage(*canvas) != axonometric, "Edge length has no visible effect");
        edgeLength->setValue(2);
        require(modelImage(*canvas) == axonometric, "Restoring edge length did not restore the model");

        auto* mode = child<QComboBox>(window, "rotationMode");
        auto* axis = child<QComboBox>(window, "rotationAxis");
        child<QDoubleSpinBox>(window, "translateX")->setValue(2);
        for (int i = 0; i < 3; ++i) {
            invoke(window, "rebuildModel");
            invoke(window, "applyTranslate");
            const auto before = modelImage(*canvas);
            mode->setCurrentIndex(1);
            axis->setCurrentIndex(i);
            invoke(window, "applyRotate");
            require(modelImage(*canvas) != before, "Center rotation UI did not rotate");
            checkBounds(*canvas);
        }

        invoke(window, "rebuildModel");
        auto* error = child<QLabel>(window, "lineError");
        auto* button = child<QPushButton>(window, "rotateAroundLineButton");
        for (const char* name : {"lineBX", "lineBY", "lineBZ"})
            child<QDoubleSpinBox>(window, name)->setValue(0);
        const auto beforeInvalid = modelImage(*canvas);
        button->click();
        require(!error->isHidden(), "Coincident axis points did not show an error");
        require(modelImage(*canvas) == beforeInvalid, "Invalid line changed the model");
        child<QDoubleSpinBox>(window, "lineBZ")->setValue(1);
        button->click();
        require(error->isHidden(), "Valid axis did not clear the error");
        require(modelImage(*canvas) != beforeInvalid, "Arbitrary-axis UI did not rotate");
        checkBounds(*canvas);

        // The center guide follows the translated model, but stays fixed during center rotation.
        projection->setCurrentIndex(0);
        invoke(window, "rebuildModel");
        invoke(window, "applyTranslate");
        mode->setCurrentIndex(1);
        axis->setCurrentIndex(1);
        guide->setCurrentIndex(1);
        const auto centerGuide = guideMask(*canvas, false);
        require(guidePixels(centerGuide) > 50, "Coordinate guide is missing");
        invoke(window, "applyRotate");
        // Antialiased intersections with moving black edges can change a few blue pixels.
        require(maskDifference(guideMask(*canvas, false), centerGuide) < guidePixels(centerGuide) / 20 + 5,
                "Center guide moved during center rotation");
        invoke(window, "applyTranslate");
        require(guideMask(*canvas, false) != centerGuide, "Center guide did not follow model translation");
        const auto translatedGuide = guideMask(*canvas, false);
        axis->setCurrentIndex(2);
        require(guideMask(*canvas, false) != translatedGuide, "Axis selection did not update guide");

        invoke(window, "rebuildModel");
        child<QDoubleSpinBox>(window, "lineBX")->setValue(2);
        child<QDoubleSpinBox>(window, "lineBY")->setValue(1);
        child<QDoubleSpinBox>(window, "lineBZ")->setValue(0);
        require(guide->currentIndex() == 2, "Editing AB did not select its guide");
        const auto lineGuide = guideMask(*canvas, true);
        require(guidePixels(lineGuide) > 50, "Arbitrary line guide is missing");
        child<QDoubleSpinBox>(window, "lineBZ")->setValue(1);
        require(guideMask(*canvas, true) != lineGuide, "AB guide did not update with coordinates");
        const auto axonometricGuide = guideMask(*canvas, true);
        projection->setCurrentIndex(1);
        require(guideMask(*canvas, true) != axonometricGuide, "Guide did not switch projection");
        checkBounds(*canvas);
        guide->setCurrentIndex(0);
        child<QDoubleSpinBox>(window, "lineBX")->setValue(1);
        require(guide->currentIndex() == 0, "Editing re-enabled hidden guide");
        require(guidePixels(guideMask(*canvas, true)) == 0, "Hidden AB guide was drawn");
        guide->setCurrentIndex(2);
        for (const char* name : {"lineBX", "lineBY", "lineBZ"})
            child<QDoubleSpinBox>(window, name)->setValue(0);
        require(guidePixels(guideMask(*canvas, true)) == 0, "Coincident points displayed a false line");
        for (const char* name : {"lineBX", "lineBY", "lineBZ"})
            child<QDoubleSpinBox>(window, name)->setValue(1);
        require(guidePixels(guideMask(*canvas, true)) > 10, "View-aligned axis marker is missing");

        QTemporaryDir temporary;
        require(temporary.isValid(), "Could not create temporary directory");
        const QString sourcePath = temporary.filePath("source.obj");
        const QString savedPath = temporary.filePath("saved.obj");
        {
            QFile source(sourcePath);
            require(source.open(QIODevice::WriteOnly), "Could not create OBJ fixture");
            require(source.write("v 0 0 0\nv 3 0 0\nv 0 2 0\nf 1 2 3\n") > 0,
                    "Could not write OBJ fixture");
        }
        guide->setCurrentIndex(0);
        invoke(window, "rebuildModel");
        const auto regularImage = modelImage(*canvas);
        require(window.loadObjFile(sourcePath), "UI failed to import OBJ");
        const auto importedImage = modelImage(*canvas);
        require(importedImage != regularImage, "Imported OBJ did not appear on canvas");
        invoke(window, "applyTranslate");
        require(modelImage(*canvas) != importedImage, "Imported OBJ did not transform");
        require(window.saveObjFile(savedPath), "UI failed to export OBJ");
        QFile saved(savedPath);
        require(saved.open(QIODevice::ReadOnly) && saved.readAll().contains("v 2"),
                "UI did not save transformed coordinates");
        invoke(window, "resetModel");
        require(modelImage(*canvas) == importedImage, "Reset did not restore imported OBJ");
        require(!window.loadObjFile(temporary.filePath("missing.obj")),
                "Missing OBJ was reported as loaded");
        require(modelImage(*canvas) == importedImage, "Failed import replaced current model");
        {
            QFile invalid(temporary.filePath("invalid.obj"));
            require(invalid.open(QIODevice::WriteOnly), "Could not create invalid OBJ fixture");
            invalid.write("v 0 0 0\nf 1 2 3\n");
            invalid.close();
            require(!window.loadObjFile(invalid.fileName()), "Invalid OBJ was reported as loaded");
            require(modelImage(*canvas) == importedImage, "Invalid import replaced current model");
        }

        auto* renderMode = child<QComboBox>(window, "renderModeBox");
        auto* overlapDemo = child<QCheckBox>(window, "overlapDemoBox");
        solid->setCurrentIndex(1);
        invoke(window, "rebuildModel");
        const auto cubeWireframe = modelImage(*canvas);
        renderMode->setCurrentIndex(1);
        const auto filled = modelImage(*canvas);
        require(filled != cubeWireframe, "Z-buffer mode did not change the image");
        overlapDemo->setChecked(true);
        const auto scene = modelImage(*canvas);
        const QString zScreenshotDir = qEnvironmentVariable("LAB6_SCREENSHOT_DIR");
        if (!zScreenshotDir.isEmpty()) {
            QDir().mkpath(zScreenshotDir);
            render(window).save(zScreenshotDir + "/lab8-zbuffer.png");
        }
        require(scene != filled, "Overlapping scene did not change the image");
        int orangePixels = 0;
        int greenPixels = 0;
        for (int y = 0; y < scene.height(); ++y)
            for (int x = 0; x < scene.width(); ++x) {
                const QRgb pixel = scene.pixel(x, y);
                if (pixel == qRgb(220, 112, 70)) ++orangePixels;
                if (pixel == qRgb(104, 165, 91)) ++greenPixels;
            }
        require(orangePixels > 100 && greenPixels > 100,
                "All three overlapping objects must be visible in Z-buffer mode");
        invoke(window, "applyRotate");
        require(modelImage(*canvas) != scene, "Z-buffer mode ignored model transformation");
        overlapDemo->setChecked(false);
        renderMode->setCurrentIndex(0);

        // Лаба 9 — Михаил — режимы закраски, свет, тун и текстура.
        invoke(window, "rebuildModel");
        auto* lightX = child<QDoubleSpinBox>(window, "lightX");
        auto* diffuse = child<QDoubleSpinBox>(window, "diffuse");
        auto* culling = child<QCheckBox>(window, "cullBackfaces");
        auto* textureChoice = child<QComboBox>(window, "textureBox");

        renderMode->setCurrentIndex(1);
        const auto flatCube = modelImage(*canvas);
        renderMode->setCurrentIndex(2);
        require(culling->isChecked(), "Gouraud must enable backface culling");
        const auto gouraud = modelImage(*canvas);
        require(gouraud != flatCube, "Gouraud mode did not change the image");
        lightX->setValue(lightX->value() + 5.0);
        require(modelImage(*canvas) != gouraud, "Light position has no effect on Gouraud");
        lightX->setValue(4.0);

        culling->setChecked(false);
        renderMode->setCurrentIndex(3);
        require(culling->isChecked(), "Phong must enable backface culling");
        require(modelImage(*canvas) != flatCube, "Phong mode did not change the image");
        culling->setChecked(false);
        renderMode->setCurrentIndex(4);
        require(culling->isChecked(), "Toon must enable backface culling");
        const auto toon = modelImage(*canvas);
        diffuse->setValue(0.0);
        require(modelImage(*canvas) != toon, "Light intensity has no effect on toon bands");
        diffuse->setValue(1.0);

        culling->setChecked(false);
        renderMode->setCurrentIndex(5);
        require(culling->isChecked(), "Texture must enable backface culling");
        const auto textured = modelImage(*canvas);
        require(textured != flatCube, "Texture mode did not change the image");
        std::set<QRgb> textureColors;
        for (int y = 0; y < textured.height(); ++y) {
            for (int x = 0; x < textured.width(); ++x) {
                textureColors.insert(textured.pixel(x, y));
            }
        }
        require(textureColors.size() > 5, "Texture mode shows too few colors");
        textureChoice->setCurrentIndex(1);
        require(modelImage(*canvas) != textured, "Texture selection did not change the image");
        textureChoice->setCurrentIndex(0);
        renderMode->setCurrentIndex(0);

        auto* viewY = child<QDoubleSpinBox>(window, "viewDirY");
        auto* azimuth = child<QDoubleSpinBox>(window, "orbitAzimuth");
        projection->setCurrentIndex(0);
        culling->setChecked(true);
        child<QPushButton>(window, "buildRevolutionButton")->click();
        const auto revolution = modelImage(*canvas);
        viewY->setValue(1);
        child<QPushButton>(window, "applyViewDirectionButton")->click();
        require(modelImage(*canvas) != revolution, "Custom overview did not change the revolution view");
        require(window.saveObjFile(temporary.filePath("revolution.obj")), "Could not save revolution");
        require(window.loadObjFile(temporary.filePath("revolution.obj")), "Could not reload revolution");

        invoke(window, "rebuildModel");
        projection->setCurrentIndex(2);
        require(azimuth->isEnabled() && !viewY->isEnabled(), "Orbit controls conflict with custom overview");
        require(window.saveObjFile(temporary.filePath("before-orbit.obj")), "Could not save cube before orbit");
        const auto orbitWireframe = modelImage(*canvas);
        azimuth->setValue(70);
        require(modelImage(*canvas) != orbitWireframe, "Culled wireframe ignored camera orbit");
        renderMode->setCurrentIndex(1);
        const auto orbitFilled = modelImage(*canvas);
        azimuth->setValue(105);
        require(modelImage(*canvas) != orbitFilled, "Z-buffer ignored camera orbit");
        require(window.saveObjFile(temporary.filePath("after-orbit.obj")), "Could not save cube after orbit");
        QFile beforeOrbit(temporary.filePath("before-orbit.obj"));
        QFile afterOrbit(temporary.filePath("after-orbit.obj"));
        require(beforeOrbit.open(QIODevice::ReadOnly) && afterOrbit.open(QIODevice::ReadOnly) &&
                beforeOrbit.readAll() == afterOrbit.readAll(), "Orbit changed the model geometry");
        culling->setChecked(false);
        renderMode->setCurrentIndex(0);

        // Optional screenshots for visual inspection; normal CTest runs do not write them.
        const QString screenshots = qEnvironmentVariable("LAB6_SCREENSHOT_DIR");
        if (!screenshots.isEmpty()) {
            QDir().mkpath(screenshots);
            invoke(window, "rebuildModel");
            projection->setCurrentIndex(0);
            mode->setCurrentIndex(1);
            axis->setCurrentIndex(2);
            guide->setCurrentIndex(1);
            scroll->verticalScrollBar()->setValue(0);
            render(window).save(screenshots + "/axonometric.png");
            invoke(window, "applyTranslate");
            scroll->ensureWidgetVisible(mode);
            render(window).save(screenshots + "/center-axis.png");
            projection->setCurrentIndex(1);
            render(window).save(screenshots + "/perspective.png");
            invoke(window, "rebuildModel");
            child<QDoubleSpinBox>(window, "lineBX")->setValue(2);
            child<QDoubleSpinBox>(window, "lineBY")->setValue(1);
            child<QDoubleSpinBox>(window, "lineBZ")->setValue(0);
            scroll->ensureWidgetVisible(button);
            render(window).save(screenshots + "/line-controls.png");
        }

        // Лаба 9 — Михаил — скриншоты текстуры и шейдинга для отчёта.
        const QString lab9Shots = qEnvironmentVariable("LAB9_SCREENSHOT_DIR");
        if (!lab9Shots.isEmpty()) {
            QDir().mkpath(lab9Shots);
            projection->setCurrentIndex(0);
            guide->setCurrentIndex(0);
            // Отсечение нелицевых граней во всех демонстрационных режимах.
            culling->setChecked(true);
            // Классический ракурс (1,1,1): видны три грани и разница освещения.
            child<QDoubleSpinBox>(window, "viewDirX")->setValue(1);
            child<QDoubleSpinBox>(window, "viewDirY")->setValue(1);
            child<QDoubleSpinBox>(window, "viewDirZ")->setValue(1);
            child<QPushButton>(window, "applyViewDirectionButton")->click();
            const char* solidNames[] = {"tetrahedron", "cube", "octahedron"};

            renderMode->setCurrentIndex(5);
            for (int i = 0; i < 3; ++i) {
                solid->setCurrentIndex(i);
                invoke(window, "rebuildModel");
                QApplication::processEvents();
                render(window).save(lab9Shots + QString("/lab9-texture-%1.png").arg(solidNames[i]));
            }

            solid->setCurrentIndex(1);
            invoke(window, "rebuildModel");
            renderMode->setCurrentIndex(2);
            render(window).save(lab9Shots + "/lab9-gouraud-cube.png");
            renderMode->setCurrentIndex(3);
            render(window).save(lab9Shots + "/lab9-phong-cube.png");
            renderMode->setCurrentIndex(4);
            render(window).save(lab9Shots + "/lab9-toon-cube.png");
            renderMode->setCurrentIndex(5);
            invoke(window, "applyTranslate");
            render(window).save(lab9Shots + "/lab9-texture-translated.png");

            // Перспектива: по наклонной грани видно, что UV не «плывут».
            child<QDoubleSpinBox>(window, "cameraDistance")->setValue(6);
            child<QDoubleSpinBox>(window, "orbitAzimuth")->setValue(35);
            projection->setCurrentIndex(2); // перспектива с камерой-облётом
            QApplication::processEvents();
            render(window).save(lab9Shots + "/lab9-texture-perspective.png");
            renderMode->setCurrentIndex(0);
        }
        std::cout << "30 model/projection/size combinations, projection switching, camera, "
                     "three center axes, rotation guides and orbit with culling and Z-buffer passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

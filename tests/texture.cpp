#include "texture.h"
#include "uv_mapping.h"
#include "zbuffer_renderer.h"
#include "obj_io.h"

#include <QImage>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int colorCount(const QImage& image) {
    std::set<QRgb> colors;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            colors.insert(image.pixel(x, y));
        }
    }
    return static_cast<int>(colors.size());
}

void requireUvInUnitSquare(const geometry::Polygon& face, const char* message) {
    for (const geometry::Corner& corner : face.corners) {
        require(corner.hasUv, message);
        require(corner.uv.x >= -1e-9 && corner.uv.x <= 1.0 + 1e-9 &&
                corner.uv.y >= -1e-9 && corner.uv.y <= 1.0 + 1e-9, message);
    }
}

QImage renderCube(const geometry::Texture* texture, geometry::ShadingMode mode, bool cull) {
    const geometry::Polyhedron cube = geometry::withFaceUv(
        geometry::makeRegularSolid(geometry::RegularSolid::Hexahedron, 2.0));
    const geometry::RasterObject object{&cube, qRgb(66, 133, 194), texture};

    geometry::RenderOptions options;
    options.mode = mode;
    options.useVertexNormals = mode != geometry::ShadingMode::Flat;

    const geometry::ProjectionView frame =
        geometry::Projection::fixedView(geometry::ProjectionType::Axonometric, 6.0);
    return geometry::ZBufferRenderer::render(
        {object}, frame, QSize(100, 100), QPointF(50, 50), 20.0, cull, options);
}

} // namespace

int main() {
    try {
        // 1. Шахматка: в центрах клеток ровно два цвета.
        geometry::Texture board = geometry::Texture::checkerboard(
            64, QColor(255, 0, 0), QColor(0, 0, 255), 8);
        require(!board.isNull() && board.size() == QSize(64, 64), "Checkerboard was not created");
        std::set<QRgb> checkerColors;
        for (int i = 0; i < 16; ++i) {
            for (int j = 0; j < 16; ++j) {
                checkerColors.insert(board.sample((i + 0.5) / 16.0, (j + 0.5) / 16.0).rgb());
            }
        }
        require(checkerColors.size() == 2, "Checkerboard must contain exactly two colors");

        // 2. Билинейная фильтрация: середина между красным и синим — фиолетовая.
        QImage gradient(2, 1, QImage::Format_RGB32);
        gradient.setPixelColor(0, 0, QColor(255, 0, 0));
        gradient.setPixelColor(1, 0, QColor(0, 0, 255));
        const geometry::Texture blend = geometry::Texture::fromImage(gradient);
        const QColor middle = blend.sample(0.5, 0.5);
        require(std::abs(middle.red() - 128) <= 2 && std::abs(middle.blue() - 128) <= 2 &&
                middle.green() == 0, "Bilinear filtering did not blend neighbours");

        // 3. Repeat и Clamp.
        board.setWrap(geometry::Texture::Wrap::Repeat);
        require(board.sample(1.25, 0.3) == board.sample(0.25, 0.3), "Repeat did not wrap u");
        require(board.sample(-0.75, 0.3) == board.sample(0.25, 0.3), "Repeat did not wrap negative u");
        board.setWrap(geometry::Texture::Wrap::Clamp);
        require(board.sample(-0.5, 0.3) == board.sample(0.0, 0.3), "Clamp did not repeat the edge");
        require(board.sample(1.5, 0.3) == board.sample(1.0, 0.3), "Clamp did not repeat the edge");

        // 4. Развёртка правильных многогранников.
        for (auto solid : {geometry::RegularSolid::Tetrahedron,
                           geometry::RegularSolid::Hexahedron,
                           geometry::RegularSolid::Octahedron,
                           geometry::RegularSolid::Icosahedron,
                           geometry::RegularSolid::Dodecahedron}) {
            const auto model = geometry::makeRegularSolid(solid, 2.0);
            const auto mapped = geometry::withFaceUv(model);
            require(mapped.faces().size() == model.faces().size(),
                    "UV mapping changed the face count");
            for (const auto& face : mapped.faces()) {
                require(face.corners.size() == face.vertexIndices.size(),
                        "UV mapping did not fill every face corner");
                requireUvInUnitSquare(face, "UV coordinates are outside [0, 1]");
            }
        }

        // Куб: каждая грань натягивает всю текстуру.
        const auto cube = geometry::withFaceUv(
            geometry::makeRegularSolid(geometry::RegularSolid::Hexahedron, 2.0));
        for (const auto& face : cube.faces()) {
            double uMin = 1e9, uMax = -1e9, vMin = 1e9, vMax = -1e9;
            for (const auto& corner : face.corners) {
                uMin = std::min(uMin, corner.uv.x);
                uMax = std::max(uMax, corner.uv.x);
                vMin = std::min(vMin, corner.uv.y);
                vMax = std::max(vMax, corner.uv.y);
            }
            require(std::abs(uMin) < 1e-9 && std::abs(uMax - 1.0) < 1e-9 &&
                    std::abs(vMin) < 1e-9 && std::abs(vMax - 1.0) < 1e-9,
                    "Cube face does not cover the whole texture");
        }

        // 5. OBJ: заданные vt сохраняются, отсутствующие заполняются.
        std::istringstream withVt(
            "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
            "vt 0 0\nvt 1 0\nvt 0 1\n"
            "f 1/1 2/2 3/3\n");
        const auto imported = geometry::readObj(withVt);
        const auto kept = geometry::withFaceUvIfMissing(imported);
        require(kept.faces()[0].corners[1].hasUv &&
                std::abs(kept.faces()[0].corners[1].uv.x - 1.0) < 1e-9,
                "OBJ texture coordinates were overwritten");

        std::istringstream plain("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
        const auto filled = geometry::withFaceUvIfMissing(geometry::readObj(plain));
        require(filled.faces()[0].corners.size() == 3 &&
                filled.faces()[0].corners[0].hasUv,
                "OBJ without vt did not get generated texture coordinates");

        // 6. Преобразования не портят UV.
        geometry::Polyhedron moved = geometry::withFaceUv(
            geometry::makeRegularSolid(geometry::RegularSolid::Hexahedron, 2.0));
        const geometry::Point before = moved.faces()[0].corners[0].uv;
        moved.rotate(0.7, 'x');
        moved.scale(2.0, 0.5, 1.5);
        moved.translate(1.0, -2.0, 0.5);
        require(std::abs(moved.faces()[0].corners[0].uv.x - before.x) < 1e-9 &&
                std::abs(moved.faces()[0].corners[0].uv.y - before.y) < 1e-9,
                "Affine transformation changed texture coordinates");

        // 7. Рендеринг: плоская закраска — один цвет, текстура — много.
        const geometry::Texture checker = geometry::Texture::checkerboard(
            128, QColor(250, 250, 250), QColor(20, 20, 20), 8);
        const QImage flat = renderCube(nullptr, geometry::ShadingMode::Flat, false);
        require(colorCount(flat) == 2, "Flat shading must use one object color on white");

        const QImage textured = renderCube(&checker, geometry::ShadingMode::Texture, false);
        require(colorCount(textured) > 8, "Texture mode does not show the checkerboard");
        require(textured != flat, "Texture mode did not change the image");

        // Нет текстуры — режим деградирует до плоского цвета.
        require(renderCube(nullptr, geometry::ShadingMode::Texture, false) == flat,
                "Texture mode without a texture must fall back to flat color");

        // Отсечение нелицевых граней не должно менять видимую поверхность:
        // у выпуклого куба задние грани и так закрыты Z-буфером.
        require(renderCube(&checker, geometry::ShadingMode::Texture, true) == textured,
                "Backface culling changed the visible texture");

        std::cout << "Texture sampling, wrap modes, UV unwrapping and textured rendering passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

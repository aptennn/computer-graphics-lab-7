#include "zbuffer_renderer.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

geometry::Polyhedron inCameraSpace(std::vector<geometry::Point> vertices,
                                   std::vector<geometry::Polygon> faces) {
    geometry::Polyhedron model(std::move(vertices), std::move(faces));
    constexpr double pi = 3.14159265358979323846;
    const auto inverse = geometry::Mat4::rotationY(pi / 4.0) *
        geometry::Mat4::rotationX(-std::atan(1.0 / std::sqrt(2.0)));
    model.applyMatrix(inverse);
    return model;
}

geometry::Polyhedron triangle(double z) {
    return inCameraSpace({{-1, -1, z}, {1, -1, z}, {0, 1, z}}, {{{0, 1, 2}}});
}

QImage render(const std::vector<geometry::RasterObject>& objects,
              geometry::ProjectionType type = geometry::ProjectionType::Axonometric) {
    return geometry::ZBufferRenderer::render(objects, type, 4.0, QSize(100, 100), QPointF(50, 50), 20);
}

QImage renderLighting(const geometry::Polyhedron& model, const geometry::ProjectionView& frame,
                      const geometry::RenderOptions& options) {
    return geometry::ZBufferRenderer::render({{&model, qRgb(180, 180, 180)}}, frame,
                                            QSize(100, 100), QPointF(50.5, 50.5), 20, false, options);
}

void testLightingUnderViewRotation() {
    using namespace geometry;
    const Corner corner{{1, 0, 0}, {}};
    const Polyhedron model({{-1, -1, 0}, {1, -1, 0}, {0, 1, 0}},
                           {{{0, 1, 2}, {corner, corner, corner}}});
    ProjectionView frame{ProjectionType::Axonometric, 4.0, Mat4::identity(),
                         Projection::axonometricMatrix()};
    RenderOptions options;
    options.useVertexNormals = true;
    options.light.position = {4, 0, 0};
    for (auto mode : {ShadingMode::Phong, ShadingMode::Toon}) {
        options.mode = mode;
        frame.view = Mat4::identity();
        const auto color = renderLighting(model, frame, options).pixel(50, 50);
        const int expected = mode == ShadingMode::Toon ? 234 : 180;
        require(color == qRgb(expected, expected, expected), "Pixel did not face the light");
        frame.view = Mat4::rotationZ(std::acos(-1.0) / 2.0);
        require(renderLighting(model, frame, options).pixel(50, 50) == color,
                "Rotating the camera changed lighting at the same model point");
    }
}

void testToonInterpolatedNormals() {
    using namespace geometry;
    const double nx = std::sqrt(0.99);
    const Corner right{{nx, 0, 0.1}, {}};
    const Corner left{{-nx, 0, 0.1}, {}};
    const Polyhedron model({{-1, -1, 0}, {1, -1, 0}, {0, 1, 0}},
                           {{{0, 1, 2}, {right, right, left}}});
    const ProjectionView frame{ProjectionType::Axonometric, 4.0, Mat4::identity(),
                               Projection::axonometricMatrix()};
    RenderOptions options;
    options.mode = ShadingMode::Toon;
    options.useVertexNormals = true;
    options.light.position = {0, 0, 10};
    // В вершинах все тона тёмные. В центре веса 1/4, 1/4, 1/2:
    // нормаль (0, 0, 0.1) после нормализации направлена точно на источник.
    require(renderLighting(model, frame, options).pixel(50, 50) == qRgb(234, 234, 234),
            "Toon must normalize the interpolated normal and shade per pixel");
}

void testNormalsOnFacesWithUv() {
    using namespace geometry;
    const auto cube = makeRegularSolid(RegularSolid::Hexahedron);
    auto faces = cube.faces();
    for (auto& face : faces) {
        face.corners.resize(face.vertexIndices.size());
        for (auto& corner : face.corners) {
            corner.hasUv = true;
            corner.normal = {}; // Проверяем именно восстановление отсутствующих нормалей.
        }
    }
    faces.front().corners.front().normal = {-1, 0, 0};
    const Polyhedron model(cube.vertices(), std::move(faces));
    auto withNormals = model;
    computeVertexNormals(withNormals, NormalMode::Smooth, true);

    const auto frame = Projection::fixedView(ProjectionType::Axonometric, 4.0);
    RenderOptions options;
    options.useVertexNormals = true;
    for (const auto mode : {ShadingMode::Gouraud, ShadingMode::Phong, ShadingMode::Toon}) {
        options.mode = mode;
        require(renderLighting(model, frame, options) == renderLighting(withNormals, frame, options),
                "UVs prevented generation of missing shading normals");
    }
}

void testCubeSharpEdges() {
    using namespace geometry;
    auto cube = makeRegularSolid(RegularSolid::Hexahedron);
    cube.scale(1.3, 0.8, 1.1);
    cube.rotate(0.3, 'z');
    for (auto type : {ProjectionType::Axonometric, ProjectionType::Perspective}) {
        const auto frame = Projection::fixedView(type, 6.0);
        for (auto mode : {ShadingMode::Gouraud, ShadingMode::Phong, ShadingMode::Toon}) {
            RenderOptions options;
            options.mode = mode;
            options.light = {{4, 4, 6}, 0.15, 0.85};
            // Эталон использует геометрическую нормаль каждой грани.
            options.useVertexNormals = false;
            const auto expected = renderLighting(cube, frame, options);
            options.useVertexNormals = true;
            require(renderLighting(cube, frame, options) == expected,
                    "Vertex shading rounded a sharp cube edge");
            auto smoothCube = cube;
            computeVertexNormals(smoothCube, NormalMode::Smooth);
            require(renderLighting(smoothCube, frame, options) != expected,
                    "Sharp-edge regression scene cannot distinguish smooth normals");
        }
    }
}

void testNearClippedLighting() {
    using namespace geometry;
    const Corner corner{{0, 0, 1}, {}};
    const Polygon face{{0, 1, 2}, {corner, corner, corner}};
    const Polyhedron model({{-1, -1, 0}, {1, -1, 0}, {0, 1, 4}}, {face});
    const ProjectionView frame{ProjectionType::Perspective, 4.0, Mat4::identity(),
                               Projection::perspectiveMatrix(4.0)};
    RenderOptions options;
    options.useVertexNormals = true;
    options.light = {{0, 0, 3}, 0.2, 0.8};
    options.mode = ShadingMode::Gouraud;
    // At the center, the world-space weights are 1/4, 1/4 and 1/2 for colors 166, 166 and 36.
    require(renderLighting(model, frame, options).pixel(50, 50) == qRgb(101, 101, 101),
            "Gouraud lost perspective-correct vertex colors after near clipping");
    options.mode = ShadingMode::Phong;
    require(renderLighting(model, frame, options).pixel(50, 50) == qRgb(180, 180, 180),
            "Phong did not shade the clipped triangle center with its interpolated normal");
    options.mode = ShadingMode::Toon;
    require(renderLighting(model, frame, options).pixel(50, 50) == qRgb(234, 234, 234),
            "Toon lost its bright band after near clipping");

    const Polyhedron onNearPlane({{-1, -1, 0}, {0.01, -0.01, 0.99 * 4.0}, {0, 1, 4}}, {face});
    require(renderLighting(onNearPlane, frame, options).pixel(50, 50) != qRgb(255, 255, 255),
            "A vertex on the near plane prevented part of the triangle from being drawn");
}
}

int main() {
    try {
        const auto near = triangle(1);
        const auto far = triangle(-1);
        const QRgb blue = qRgb(40, 100, 220);
        const QRgb red = qRgb(220, 70, 50);
        for (auto type : {geometry::ProjectionType::Axonometric,
                          geometry::ProjectionType::Perspective}) {
            const auto forward = render({{&far, red}, {&near, blue}}, type);
            const auto reverse = render({{&near, blue}, {&far, red}}, type);
            require(forward == reverse, "Object order changed Z-buffer result");
            require(forward.pixel(50, 50) == blue, "Near triangle did not cover far triangle");
            require(forward.pixel(5, 5) == qRgb(255, 255, 255), "Background was overwritten");
        }

        const auto slanted = inCameraSpace(
            {{-1, -1, 1}, {1, -1, -1}, {0, 1, -1}}, {{{0, 1, 2}}});
        const auto middle = triangle(0);
        const auto mixed = render({{&slanted, blue}, {&middle, red}});
        require(mixed == render({{&middle, red}, {&slanted, blue}}),
                "Slanted triangles depend on drawing order");
        require(mixed.pixel(42, 58) == blue && mixed.pixel(58, 58) == red,
                "Depth was not interpolated separately for each pixel");

        const auto concave = inCameraSpace(
            {{-1, -1, 0}, {1, -1, 0}, {1, 0, 0}, {0, 0, 0}, {0, 1, 0}, {-1, 1, 0}},
            {{{0, 1, 2, 3, 4, 5}}});
        const auto concaveFrame = render({{&concave, red}});
        require(concaveFrame.pixel(60, 60) == red, "Concave polygon interior was not filled");
        require(concaveFrame.pixel(60, 40) == qRgb(255, 255, 255),
                "Concave polygon notch was filled");

        const auto behind = triangle(5);
        const auto behindFrame = render({{&behind, red}}, geometry::ProjectionType::Perspective);
        require(behindFrame.pixel(50, 50) == qRgb(255, 255, 255),
                "Triangle behind perspective camera was drawn");
        const auto clipped = inCameraSpace(
            {{-1, -1, 0}, {1, -1, 0}, {0, 1, 5}}, {{{0, 1, 2}}});
        const auto clippedFrame = render({{&clipped, red}}, geometry::ProjectionType::Perspective);
        int visible = 0;
        for (int y = 0; y < 100; ++y)
            for (int x = 0; x < 100; ++x)
                if (clippedFrame.pixel(x, y) == red) ++visible;
        require(visible > 0, "Near-plane clipping removed the visible triangle portion");
        testLightingUnderViewRotation();
        testToonInterpolatedNormals();
        testNormalsOnFacesWithUv();
        testCubeSharpEdges();
        testNearClippedLighting();
        std::cout << "Z-buffer, near clipping and lighting passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

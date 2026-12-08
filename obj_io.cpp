#include "obj_io.h"

#include <charconv>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace geometry {
namespace {

[[noreturn]] void invalid(std::size_t line, const char* message) {
    throw std::runtime_error("OBJ line " + std::to_string(line) + ": " + message);
}

long long parseIndex(std::string_view token, std::size_t line) {
    long long value = 0;
    const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), value);
    if (token.empty() || error != std::errc{} || end != token.data() + token.size() || value == 0)
        invalid(line, "invalid face index");
    return value;
}

// Лаба 9 — Егор — отдельная нумерация для v, vt и vn.
std::size_t resolveIndex(std::string_view token, std::size_t count, std::size_t line,
                         const char* missing) {
    const long long index = parseIndex(token, line);
    if (index > 0) {
        if (static_cast<unsigned long long>(index) > count)
            invalid(line, missing);
        return static_cast<std::size_t>(index - 1);
    }
    // Отрицательные индексы считаются от конца соответствующего списка.
    if (static_cast<unsigned long long>(-(index + 1)) >= count)
        invalid(line, missing);
    return count - static_cast<std::size_t>(-(index + 1)) - 1;
}

double parseNumber(const std::string& token, std::size_t line) {
    std::size_t used = 0;
    double value = 0;
    try {
        value = std::stod(token, &used);
    } catch (const std::exception&) {
        invalid(line, "invalid coordinate");
    }
    if (used != token.size() || !std::isfinite(value)) invalid(line, "invalid coordinate");
    return value;
}

// Лаба 9 — Егор — разбор углов v, v/vt, v//vn и v/vt/vn.
Corner readCorner(std::string_view token, const std::vector<Point>& texcoords,
                  const std::vector<Point>& normals, std::size_t line) {
    Corner corner;
    const auto slash = token.find('/');
    if (slash == std::string_view::npos) return corner;

    token.remove_prefix(slash + 1);
    const auto secondSlash = token.find('/');
    const auto uvIndex = token.substr(0, secondSlash);
    if (!uvIndex.empty() || secondSlash == std::string_view::npos) {
        corner.uv = texcoords[resolveIndex(uvIndex, texcoords.size(), line,
                                           "face references missing texture coordinates")];
        corner.hasUv = true;
    }
    if (secondSlash != std::string_view::npos) {
        const auto normalIndex = token.substr(secondSlash + 1);
        corner.normal = normals[resolveIndex(normalIndex, normals.size(), line,
                                             "face references a missing normal")];
    }
    return corner;
}

bool hasNormal(const Corner& corner) {
    const Point& n = corner.normal;
    return n.x != 0.0 || n.y != 0.0 || n.z != 0.0;
}

} // namespace

Polyhedron readObj(std::istream& input) {
    std::vector<Point> vertices;
    std::vector<Point> texcoords, normals;
    std::vector<Polygon> faces;
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        const auto comment = line.find('#');
        if (comment != std::string::npos) line.resize(comment);
        std::istringstream fields(line);
        std::string tag;
        if (!(fields >> tag)) continue;
        // Лаба 9 — Егор — чтение координат v, vt и vn.
        if (tag == "v" || tag == "vt" || tag == "vn") {
            std::vector<double> coordinates;
            std::string token;
            while (fields >> token) coordinates.push_back(parseNumber(token, lineNumber));
            if (tag == "vt") {
                if (coordinates.empty() || coordinates.size() > 3)
                    invalid(lineNumber, "texture coordinates need u and optional v and w");
                coordinates.resize(3);
                texcoords.push_back({coordinates[0], coordinates[1], coordinates[2]});
                continue;
            }
            if (tag == "vn") {
                if (coordinates.size() != 3) invalid(lineNumber, "normal needs x y z");
                normals.push_back({coordinates[0], coordinates[1], coordinates[2]});
                continue;
            }
            if (coordinates.size() < 3 || coordinates.size() > 4)
                invalid(lineNumber, "vertex needs x y z and optional w");
            const double w = coordinates.size() == 4 ? coordinates[3] : 1.0;
            if (w == 0.0) invalid(lineNumber, "vertex w must be nonzero");
            const Point point{coordinates[0] / w, coordinates[1] / w, coordinates[2] / w};
            if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
                invalid(lineNumber, "vertex coordinate is out of range");
            vertices.push_back(point);
        } else if (tag == "f") {
            // Лаба 9 — Егор — привязка OBJ-атрибутов к углам грани.
            Polygon face;
            std::string token;
            bool hasAttributes = false;
            while (fields >> token) {
                const auto slash = token.find('/');
                const std::string_view vertexIndex = std::string_view(token).substr(0, slash);
                face.vertexIndices.push_back(resolveIndex(vertexIndex, vertices.size(), lineNumber,
                                                           "face references a missing vertex"));
                face.corners.push_back(readCorner(token, texcoords, normals, lineNumber));
                hasAttributes |= slash != std::string::npos;
            }
            if (face.vertexIndices.size() < 3) invalid(lineNumber, "face needs at least three vertices");
            if (!hasAttributes) face.corners.clear();
            faces.push_back(std::move(face));
        }
        // Other OBJ records describe data not represented by Polyhedron.
    }
    if (input.bad()) throw std::runtime_error("Could not read OBJ data");
    if (vertices.empty() || faces.empty())
        throw std::runtime_error("OBJ needs vertices and faces");
    try {
        return {std::move(vertices), std::move(faces)};
    } catch (const std::invalid_argument& error) {
        throw std::runtime_error("Invalid OBJ geometry: " + std::string(error.what()));
    }
}

// Лаба 9 — Егор — сохранение vt/vn и ссылок на них.
void writeObj(std::ostream& output, const Polyhedron& model) {
    output << "# Wavefront OBJ exported by computer_graphics7\n" << std::setprecision(17);
    for (const Point& vertex : model.vertices())
        output << "v " << vertex.x << ' ' << vertex.y << ' ' << vertex.z << '\n';
    for (const Polygon& face : model.faces()) {
        for (const Corner& corner : face.corners) {
            if (corner.hasUv) {
                output << "vt " << corner.uv.x << ' ' << corner.uv.y;
                if (corner.uv.z != 0.0) output << ' ' << corner.uv.z;
                output << '\n';
            }
            if (hasNormal(corner))
                output << "vn " << corner.normal.x << ' ' << corner.normal.y << ' ' << corner.normal.z << '\n';
        }
    }
    std::size_t uvIndex = 0, normalIndex = 0;
    for (const Polygon& face : model.faces()) {
        output << 'f';
        for (std::size_t i = 0; i < face.vertexIndices.size(); ++i) {
            output << ' ' << face.vertexIndices[i] + 1;
            if (face.corners.empty()) continue;
            const Corner& corner = face.corners[i];
            const bool normal = hasNormal(corner);
            if (corner.hasUv || normal) output << '/';
            if (corner.hasUv) output << ++uvIndex;
            if (normal) output << '/' << ++normalIndex;
        }
        output << '\n';
    }
    if (!output) throw std::runtime_error("Could not write OBJ data");
}

} // namespace geometry

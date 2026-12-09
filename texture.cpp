#include "texture.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace geometry {

Texture Texture::checkerboard(int size, QColor first, QColor second, int cells) {
    if (size <= 0 || cells <= 0 || size / cells < 1) {
        throw std::invalid_argument("Texture size and cell count must be positive");
    }

    QImage image(size, size, QImage::Format_RGB32);
    const int cell = size / cells; // сторона одной клетки в пикселях
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            // Номер клетки по X плюс номер по Y: чётность даёт шахматный порядок.
            const bool odd = ((x / cell) + (y / cell)) % 2 != 0;
            image.setPixelColor(x, y, odd ? second : first);
        }
    }

    Texture texture;
    texture.image_ = image;
    return texture;
}

Texture Texture::uvGrid(int size, int divisions) {
    if (size <= 0 || divisions <= 0) {
        throw std::invalid_argument("Grid size and divisions must be positive");
    }
    const int step = size / divisions;
    if (step < 2) {
        throw std::invalid_argument("Too many divisions for this texture size");
    }

    QImage image(size, size, QImage::Format_RGB32);
    image.fill(Qt::white);
    const QColor line(40, 70, 110);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            // Линия толщиной 2 пикселя каждые step пикселей.
            const bool onLine = (x % step < 2) || (y % step < 2);
            if (onLine) image.setPixelColor(x, y, line);
        }
    }

    Texture texture;
    texture.image_ = image;
    return texture;
}

Texture Texture::fromImage(const QImage& image) {
    Texture texture;
    // RGB32 — единый формат: 4 байта на пиксель, с ним просто работать через QRgb*.
    texture.image_ = image.convertToFormat(QImage::Format_RGB32);
    return texture;
}

QRgb Texture::texel(int x, int y) const {
    const int width = image_.width();
    const int height = image_.height();

    // Приводим координаты в пределы картинки: повтор или прижатие к краю.
    if (wrap_ == Wrap::Clamp) {
        x = std::clamp(x, 0, width - 1);
        y = std::clamp(y, 0, height - 1);
    } else {
        // Остаток может быть отрицательным, поэтому добавляем width/height.
        x = ((x % width) + width) % width;
        y = ((y % height) + height) % height;
    }

    const QRgb* row = reinterpret_cast<const QRgb*>(image_.constScanLine(y));
    return row[x];
}

QColor Texture::sample(double u, double v) const {
    if (image_.isNull()) return Qt::white;
    if (!std::isfinite(u) || !std::isfinite(v)) return Qt::white;

    const int width = image_.width();
    const int height = image_.height();

    // Пиксель с индексом 0 занимает на текстуре квадрат [0,1]x[0,1],
    // поэтому его центр — 0.5. Вычитаем 0.5, чтобы uv попадали в центры.
    const double x = u * width - 0.5;
    // В OBJ и OpenGL v=0 — низ картинки, а в QImage строка 0 — верх. Переворачиваем.
    const double y = (1.0 - v) * height - 0.5;

    // Левый верхний угол «квадрата» вокруг точки и доли внутри него.
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    const double fx = x - x0;
    const double fy = y - y0;

    const QRgb p00 = texel(x0,     y0);
    const QRgb p10 = texel(x0 + 1, y0);
    const QRgb p01 = texel(x0,     y0 + 1);
    const QRgb p11 = texel(x0 + 1, y0 + 1);

    // Веса четырёх соседей: чем ближе пиксель, тем больше его вклад.
    const double w00 = (1.0 - fx) * (1.0 - fy);
    const double w10 = fx * (1.0 - fy);
    const double w01 = (1.0 - fx) * fy;
    const double w11 = fx * fy;

    const int r = static_cast<int>(std::lround(
        w00 * qRed(p00)   + w10 * qRed(p10)   + w01 * qRed(p01)   + w11 * qRed(p11)));
    const int g = static_cast<int>(std::lround(
        w00 * qGreen(p00) + w10 * qGreen(p10) + w01 * qGreen(p01) + w11 * qGreen(p11)));
    const int b = static_cast<int>(std::lround(
        w00 * qBlue(p00)  + w10 * qBlue(p10)  + w01 * qBlue(p01)  + w11 * qBlue(p11)));

    return QColor(r, g, b);
}

} // namespace geometry

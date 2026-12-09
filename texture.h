#ifndef COMPUTER_GRAPHICS7_TEXTURE_H
#define COMPUTER_GRAPHICS7_TEXTURE_H

#include <QColor>
#include <QImage>
#include <QSize>

namespace geometry {

    // Лаба 9 — Михаил — текстура: картинка + правила выборки цвета по (u, v).
    class Texture {
    public:
        // Что делать с координатами за пределами [0, 1].
        enum class Wrap {
            Repeat, // повторять картинку (шахматка, обои)
            Clamp   // растягивать крайний пиксель
        };

        Texture() = default;

        // Клетчатая текстура: удобно проверять, что UV не «плывут» на наклонной грани.
        static Texture checkerboard(int size,
                                    QColor first = QColor(250, 250, 250),
                                    QColor second = QColor(45, 45, 45),
                                    int cells = 8);

        // Сетка из линий: видно, как UV растягиваются по грани.
        static Texture uvGrid(int size, int divisions = 8);

        // Любая картинка (PNG/JPG), загруженная из файла или созданная в тесте.
        static Texture fromImage(const QImage& image);

        void setWrap(Wrap wrap) { wrap_ = wrap; }
        Wrap wrap() const { return wrap_; }

        bool isNull() const { return image_.isNull(); }
        QSize size() const { return image_.size(); }

        // Цвет в точке (u, v). Билинейная фильтрация + Repeat/Clamp.
        QColor sample(double u, double v) const;

    private:
        // Один тексель с учётом wrap. Координаты могут быть любыми, в том числе < 0.
        QRgb texel(int x, int y) const;

        QImage image_;
        Wrap wrap_ = Wrap::Repeat;
    };

} // namespace geometry
#endif //COMPUTER_GRAPHICS7_TEXTURE_H

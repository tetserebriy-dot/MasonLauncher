// SPDX-License-Identifier: GPL-3.0-only
#include "PixelTiles.h"

#include <QImage>
#include <QPainter>
#include <QRandomGenerator>
#include <functional>

#include "ThemeSkin.h"

namespace {
/// Size in points of the drawing, a point is 2x2 pixels. The middle is repeated on wide buttons.
constexpr int c_width = 98;
constexpr int c_height = 37;
constexpr int c_scale = 2;
/// How far the noise goes from the color, of 255
constexpr int c_noise = 5;

QColor shifted(const QColor& color, int delta)
{
    return { qBound(0, color.red() + delta, 255), qBound(0, color.green() + delta, 255), qBound(0, color.blue() + delta, 255) };
}

/// Short horizontal strokes look like a material, single points look like dirt.
/// The color of a stroke depends on its level, from -1 to 1.
void drawStrokes(QImage& image, quint32 seed, const std::function<QColor(double)>& colorOf)
{
    QRandomGenerator random(seed);
    for (int y = 0; y < image.height(); y++) {
        for (int x = 0; x < image.width();) {
            const int length = random.bounded(1, 5);
            const QColor color = colorOf(random.generateDouble() * 2 - 1);
            for (int i = 0; i < length && x < image.width(); i++, x++) {
                image.setPixelColor(x, y, color);
            }
        }
    }
}

/// Edges for the style sheet: 4 pixels, 6 at the bottom
void writeTile(const QString& file, const QColor& color, const QColor& light, const QColor& dark, const QColor& outline)
{
    QImage tile(c_width, c_height, QImage::Format_RGB32);
    tile.fill(color);

    // the seed keeps all tiles the same
    drawStrokes(tile, 7, [&color](double level) { return shifted(color, qRound(level * c_noise)); });

    QPainter painter(&tile);
    painter.fillRect(1, c_height - 3, c_width - 2, 2, dark);
    painter.fillRect(c_width - 2, 1, 1, c_height - 2, dark);
    painter.fillRect(1, 1, c_width - 2, 1, light);
    painter.fillRect(1, 1, 1, c_height - 3, light);
    painter.setPen(outline);
    painter.drawRect(0, 0, c_width - 1, c_height - 1);
    painter.end();

    if (!tile.scaled(tile.size() * c_scale).save(file)) {
        qWarning() << "Could not write" << file;
    }
}
}  // namespace

void writePixelTiles(const ThemeSkin& skin, const QString& folder)
{
    const auto file = [&folder](const char* name) { return QStringLiteral("%1/tile-%2.png").arg(folder, QLatin1String(name)); };
    const QColor outline = skin.color("controlDark");
    const QColor active = skin.color("accentLight");
    const auto shade = [](const QColor& color) { return color.darker(145); };

    const QColor control = skin.color("control");
    const QColor controlHover = skin.color("controlHover");
    const QColor pressed = skin.color("selected");
    const QColor disabled = skin.color("disabled");
    writeTile(file("control"), control, skin.color("controlLight"), shade(control), outline);
    writeTile(file("control-hover"), controlHover, skin.color("controlLight"), shade(controlHover), active);
    writeTile(file("control-pressed"), pressed, shade(pressed), pressed, active);
    writeTile(file("control-disabled"), disabled, disabled, disabled, outline);

    const QColor accent = skin.color("accent");
    const QColor accentHover = skin.color("accentHover");
    const QColor accentPressed = skin.color("accentPressed");
    writeTile(file("accent"), accent, active, skin.color("accentDark"), outline);
    writeTile(file("accent-hover"), accentHover, active, skin.color("accentDark"), skin.color("text"));
    writeTile(file("accent-pressed"), accentPressed, skin.color("accentDark"), accentPressed, skin.color("text"));

    writeTile(file("stop"), skin.color("stop"), skin.color("stopLight"), skin.color("stopDark"), outline);
    writeTile(file("stop-hover"), skin.color("stopHover"), skin.color("stopLight"), skin.color("stopDark"), skin.color("text"));
}

void writeNoise(const ThemeSkin& skin, const QString& folder)
{
    if (skin.noise() == 0) {
        return;
    }
    // big, so that the eye does not notice how it is repeated
    constexpr int side = 256;
    QImage image(side, side, QImage::Format_ARGB32);
    // the same transparency changes a dark color much more with white than with black
    const int lightness = qBound(16, skin.color("window").lightness(), 239);
    drawStrokes(image, 11, [&skin, lightness](double level) {
        const bool lighter = level > 0;
        const int range = lighter ? 255 - lightness : lightness;
        QColor color(lighter ? Qt::white : Qt::black);
        color.setAlpha(qMin(255, qRound(qAbs(level) * skin.noise() * 255 / range)));
        return color;
    });
    const QString file = folder + "/noise.png";
    if (!image.scaled(image.size() * c_scale).save(file)) {
        qWarning() << "Could not write" << file;
    }
}

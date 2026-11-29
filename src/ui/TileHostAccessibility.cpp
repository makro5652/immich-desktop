#include "ui/TileHostAccessibility.h"

#include <QAccessibleWidget>
#include <QElapsedTimer>
#include <QPointer>
#include <QWidget>

namespace Aurora {

namespace {

constexpr char kTileHostProperty[] = "auroraTileHost";

class TileHostAccessible final : public QAccessibleWidget {
public:
    explicit TileHostAccessible(QWidget *host)
        : QAccessibleWidget(host)
    {
    }

    QAccessibleInterface *childAt(int x, int y) const override
    {
        QWidget *host = widget();
        QWidget *hit = host->childAt(host->mapFromGlobal(QPoint(x, y)));
        while (hit && hit->parentWidget() != host)
            hit = hit->parentWidget();
        return hit ? QAccessible::queryAccessibleInterface(hit) : nullptr;
    }

    // Only the tiles on screen are exposed; a whole library is far too many to list.
    int childCount() const override { return visibleTiles().size(); }

    QAccessibleInterface *child(int index) const override
    {
        const auto &tiles = visibleTiles();
        if (index < 0 || index >= tiles.size() || !tiles.at(index))
            return nullptr;
        return QAccessible::queryAccessibleInterface(tiles.at(index).data());
    }

    int indexOfChild(const QAccessibleInterface *child) const override
    {
        if (!child)
            return -1;
        const auto &tiles = visibleTiles();
        for (int i = 0; i < tiles.size(); ++i) {
            if (tiles.at(i) == child->object())
                return i;
        }
        return -1;
    }

private:
    // Clients ask childCount() and then child(i) for every i; rebuilding the list each
    // time is what made Qt's default quadratic, so reuse it for a short moment.
    const QList<QPointer<QWidget>> &visibleTiles() const
    {
        if (m_age.isValid() && m_age.elapsed() < 250)
            return m_tiles;
        m_tiles.clear();
        QWidget *host = widget();
        const QRect visible = host->visibleRegion().boundingRect();
        for (QObject *object : host->children()) {
            auto *tile = qobject_cast<QWidget *>(object);
            if (tile && !tile->isWindow() && tile->isVisible() &&
                tile->geometry().intersects(visible))
                m_tiles.append(tile);
        }
        m_age.start();
        return m_tiles;
    }

    mutable QList<QPointer<QWidget>> m_tiles;
    mutable QElapsedTimer m_age;
};

QAccessibleInterface *tileHostFactory(const QString &, QObject *object)
{
    auto *widget = qobject_cast<QWidget *>(object);
    if (widget && widget->property(kTileHostProperty).toBool())
        return new TileHostAccessible(widget);
    return nullptr;
}

} // namespace

void installTileHostAccessibility()
{
    QAccessible::installFactory(tileHostFactory);
}

void markAsTileHost(QWidget *host)
{
    host->setProperty(kTileHostProperty, true);
}

} // namespace Aurora

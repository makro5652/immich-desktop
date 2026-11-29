#pragma once

class QWidget;

namespace Aurora {

// Qt's default accessible hit test walks every child per lookup, which is
// quadratic and freezes the UI on grids with thousands of tiles whenever an
// accessibility client (VoiceOver, window managers) asks what is under the mouse.
void installTileHostAccessibility();
void markAsTileHost(QWidget *host);

} // namespace Aurora

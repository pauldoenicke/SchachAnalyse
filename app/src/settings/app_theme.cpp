// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/app_theme.h"

#include "settings/contrast.h"

QColor ThemeSurfaces::hovered() const
{
    return mixed(raised, ink, 0.06);
}

QColor ThemeSurfaces::line() const
{
    return mixed(raised, ink, 0.08);
}

QColor ThemeSurfaces::dim() const
{
    // The hardest areas are the lower end of the background, its motif and a button below the mouse.
    QColor color = mixed(ink, panel, 0.28);
    for (const QColor &area : {windowEnd, motif(), hovered()})
        color = withContrast(color, area, 4.5);
    return color;
}

QColor ThemeSurfaces::motif() const
{
    return silhouette.isValid() ? silhouette : mixed(window, ink, 0.05);
}

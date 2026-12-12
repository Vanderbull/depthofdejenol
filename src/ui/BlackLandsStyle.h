#pragma once
#include <QProxyStyle>

// Black Lands base style: Fusion painting. Add metric/draw tweaks here (via
// QProxyStyle overrides) once the signature is confirmed; the base is a safe
// Fusion-wrapped QProxyStyle. Keep QSS for isolated local widget adjustments.
class BlackLandsStyle : public QProxyStyle
{
public:
    BlackLandsStyle() : QProxyStyle(QStringLiteral("fusion")) {}
};
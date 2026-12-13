#pragma once

#include <QImage>
#include <QStringList>

int runProbe(const QImage &equation, QStringList backends, bool translucent,
             bool forceFailure, bool smoke);

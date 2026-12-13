#pragma once

#include <QImage>
#include <QStringList>

QStringList backendNames();
int runProbe(const QImage &equation, QStringList backends, bool translucent,
             bool forceFailure, bool smoke);

#pragma once

#include <QString>
#include <QVariantList>

// Finds the processes that keep a file or directory open by walking /proc.
// No external tool is needed, and the target is only ever read.
QVariantList findFileUsers(const QString &path, int *scannedProcesses = nullptr);

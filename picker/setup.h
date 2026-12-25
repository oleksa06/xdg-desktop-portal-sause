// What the program and its tests do alike before a window is loaded.
#pragma once

class QQmlEngine;

void setupSurface();      // before the application is made
void setupApplication();
void setupEngine(QQmlEngine& engine);

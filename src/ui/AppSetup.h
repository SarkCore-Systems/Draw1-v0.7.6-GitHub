// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

class QQmlApplicationEngine;
class Prefs;
class Session;

// Registers Draw1's types and image providers and loads the main window.
// Shared by the application and the interface tests.
bool setupDraw1(QQmlApplicationEngine &engine, Session *session, Prefs *prefs);

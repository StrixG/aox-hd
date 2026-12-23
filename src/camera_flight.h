// Scripted camera flights: they advanced once per game tick (30 Hz), now on every frame.
#pragma once

struct FlyingCamera;                                  // the match camera, see camera_flight.cpp
void cameraFlight(void* camera);                      // replaces 0x4b4a30: move to a point
void installCameraFlights();

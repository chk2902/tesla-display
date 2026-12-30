#pragma once
// Simulation für den Schreibtisch (Profil can-sim): erzeugt die CAN-Frames einer Testfahrt
// (td_core/demo_model.c) und gibt sie an denselben Empfangsweg wie echte Frames. So laufen
// Dekoder, Funkpaket und ESP-NOW wie im Auto, nur ohne Auto.

#include <stdbool.h>
#include <stdint.h>

typedef void (*sim_frame_fn)(uint8_t bus, uint32_t id, bool ext, uint8_t len, const uint8_t *data);

void sim_start(sim_frame_fn on_frame);

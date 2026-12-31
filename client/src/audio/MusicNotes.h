#pragma once

// Notes, chords and timing for the music.

namespace mv {

// Note names as MIDI numbers, for writing the tunes out.
enum : int {
    D2 = 38, F2 = 41, G2 = 43, A2 = 45, Bb2 = 46, C3 = 48, D3 = 50,
    G4 = 67, A4 = 69, Bb4 = 70, C5 = 72, Cs5 = 73, D5 = 74, E5 = 76, F5 = 77,
    E4 = 64, F4 = 65, Rest = 0,
    Eb2 = 39, D4 = 62, Eb4 = 63,
};

} // namespace mv

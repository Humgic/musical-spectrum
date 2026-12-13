#include "note_utils.hpp"

#include <charconv>
#include <cmath>
#include <stdexcept>

double noteToFreq(const std::string& note) {
    static constexpr int offsets[] = {9, 11, 0, 2, 4, 5, 7}; // A through G
    if (note.size() < 2 || note[0] < 'A' || note[0] > 'G')
        throw std::invalid_argument("Invalid note: " + note);

    int semitone = offsets[note[0] - 'A'];
    const char* digits = note.data() + 1;
    const char* end = note.data() + note.size();
    if (*digits == '#' || *digits == 'b') {
        semitone += *digits == '#' ? 1 : -1;
        ++digits;
    }
    int octave = 0;
    const auto parsed = std::from_chars(digits, end, octave);
    if (parsed.ec != std::errc{} || parsed.ptr != end || octave < -1 || octave > 15)
        throw std::invalid_argument("Invalid note: " + note);

    const int midi = (octave + 1) * 12 + semitone;
    return 440.0 * std::exp2((midi - 69) / 12.0);
}

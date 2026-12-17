#include "cp_whistle.h"
#include "cp_log.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <windows.h>
#include <mmsystem.h>

namespace cp {
namespace {

constexpr int kRate = 44100;
constexpr float kPi = 3.14159265f;

// Two notes, the second sliding up: [start s, length s, from Hz, to Hz].
struct Note {
    float at, length, from, to;
};
constexpr Note kNotes[] = {{0.00f, 0.17f, 1750.f, 1500.f}, {0.21f, 0.34f, 1500.f, 2650.f}};
constexpr float kLength = 0.60f;

std::vector<uint8_t> make_wav(int volume) {
    const int n = static_cast<int>(kLength * kRate);
    std::vector<float> s(n, 0.f);
    uint32_t seed = 22222;
    float breath = 0.f;
    for (const Note& note : kNotes) {
        const int first = static_cast<int>(note.at * kRate), count = static_cast<int>(note.length * kRate);
        float phase = 0.f;
        for (int i = 0; i < count && first + i < n; ++i) {
            const float t = static_cast<float>(i) / count, time = static_cast<float>(i) / kRate;
            const float slide = t * t * (3.f - 2.f * t);
            const float hz = (note.from + (note.to - note.from) * slide) * (1.f + 0.006f * std::sin(2.f * kPi * 28.f * time));
            phase = std::fmod(phase + 2.f * kPi * hz / kRate, 2.f * kPi);
            const float env = (std::min)({1.f, time / 0.02f, (note.length - time) / 0.06f});
            seed = seed * 1664525u + 1013904223u;
            breath += 0.35f * ((static_cast<float>(seed >> 16) / 32768.f - 1.f) - breath);
            s[first + i] += (std::max)(0.f, env) * (0.85f * std::sin(phase) + 0.05f * std::sin(2.f * phase) + 0.05f * breath);
        }
    }
    const uint32_t bytes = static_cast<uint32_t>(n) * 2;
    std::vector<uint8_t> w(44 + bytes);
    auto u32 = [&](size_t at, uint32_t v) { std::memcpy(&w[at], &v, 4); };
    auto u16 = [&](size_t at, uint16_t v) { std::memcpy(&w[at], &v, 2); };
    std::memcpy(&w[0], "RIFF", 4);
    u32(4, 36 + bytes);
    std::memcpy(&w[8], "WAVEfmt ", 8);
    u32(16, 16);
    u16(20, 1);  // PCM
    u16(22, 1);  // mono
    u32(24, kRate);
    u32(28, kRate * 2);
    u16(32, 2);
    u16(34, 16);
    std::memcpy(&w[36], "data", 4);
    u32(40, bytes);
    const float gain = 32000.f * 0.6f * volume / 100.f;
    for (int i = 0; i < n; ++i) u16(44 + i * 2, static_cast<uint16_t>(static_cast<int16_t>(s[i] * gain)));
    return w;
}

DWORD WINAPI play(void* wav) {
    if (!PlaySoundW(static_cast<LPCWSTR>(wav), nullptr, SND_MEMORY | SND_SYNC | SND_NODEFAULT))
        logf("whistle: could not be played");
    return 0;
}

}  // namespace

void whistle(int volume) {
    if (volume <= 0) return;
    static const std::vector<uint8_t> wav = make_wav((std::min)(volume, 100));  // kept: it is played from here
    static HANDLE thread = nullptr;
    if (thread) {
        if (WaitForSingleObject(thread, 0) != WAIT_OBJECT_0) return;  // still whistling
        CloseHandle(thread);
    }
    // On its own thread: opening the sound device may take a while, and the game must not wait for it.
    thread = CreateThread(nullptr, 0, play, const_cast<uint8_t*>(wav.data()), 0, nullptr);
}

}  // namespace cp

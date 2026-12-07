// Command-line Harmony Prep (no JUCE): handy for testing the core on WAV files.
//   prep_cli lead.wav harmony.wav out.wav [variation] [key root 0-11 | -1] [scale 0-7]
// Reads 16/24/32-bit PCM or 32-bit float WAV (stereo is mixed to mono).
// Writes 32-bit float mono.
#include "PrepCore.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>

static bool readWav (const char* path, std::vector<float>& out, int& fs)
{
    std::ifstream f (path, std::ios::binary);
    if (! f) return false;
    char hdr[12]; f.read (hdr, 12);
    if (std::memcmp (hdr, "RIFF", 4) || std::memcmp (hdr + 8, "WAVE", 4)) return false;
    int fmt = 0, ch = 0, bits = 0;
    while (f)
    {
        char id[4]; uint32_t size = 0;
        f.read (id, 4); f.read ((char*) &size, 4);
        if (! f) break;
        if (! std::memcmp (id, "fmt ", 4))
        {
            std::vector<char> b (size); f.read (b.data(), size);
            fmt = *(uint16_t*) &b[0]; ch = *(uint16_t*) &b[2]; fs = (int) *(uint32_t*) &b[4]; bits = *(uint16_t*) &b[14];
            if (fmt == 0xFFFE && size >= 26) fmt = *(uint16_t*) &b[24];
        }
        else if (! std::memcmp (id, "data", 4))
        {
            std::vector<unsigned char> d (size); f.read ((char*) d.data(), size);
            const int bps = bits / 8; const size_t frames = size / (bps * ch);
            out.assign (frames, 0.0f);
            for (size_t i = 0; i < frames; ++i)
            {
                double acc = 0;
                for (int c = 0; c < ch; ++c)
                {
                    const unsigned char* p = &d[(i * ch + c) * bps];
                    double v = 0;
                    if (fmt == 3 && bits == 32) { float x; std::memcpy (&x, p, 4); v = x; }
                    else if (bits == 16) v = (int16_t) (p[0] | (p[1] << 8)) / 32768.0;
                    else if (bits == 24) v = (int32_t) ((p[0] << 8) | (p[1] << 16) | (p[2] << 24)) / 2147483648.0;
                    else if (bits == 32) v = (int32_t) (p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t) p[3] << 24)) / 2147483648.0;
                    acc += v;
                }
                out[i] = (float) (acc / ch);
            }
            return true;
        }
        else f.seekg (size + (size & 1), std::ios::cur);
    }
    return false;
}

static void writeWav (const char* path, const std::vector<float>& x, int fs)
{
    std::ofstream f (path, std::ios::binary);
    const uint32_t dataBytes = (uint32_t) x.size() * 4, riff = 36 + dataBytes, fmtSize = 16, rate = (uint32_t) fs, byteRate = rate * 4;
    const uint16_t fmt = 3, ch = 1, align = 4, bits = 32;
    f.write ("RIFF", 4); f.write ((const char*) &riff, 4); f.write ("WAVE", 4);
    f.write ("fmt ", 4); f.write ((const char*) &fmtSize, 4); f.write ((const char*) &fmt, 2); f.write ((const char*) &ch, 2);
    f.write ((const char*) &rate, 4); f.write ((const char*) &byteRate, 4); f.write ((const char*) &align, 2); f.write ((const char*) &bits, 2);
    f.write ("data", 4); f.write ((const char*) &dataBytes, 4); f.write ((const char*) x.data(), dataBytes);
}

int main (int argc, char** argv)
{
    if (argc < 4) { std::fprintf (stderr, "usage: prep_cli lead.wav harmony.wav out.wav [variation] [root|-1] [scale]\n"); return 2; }
    std::vector<float> lead, harm; int fs1 = 0, fs2 = 0;
    if (! readWav (argv[1], lead, fs1) || ! readWav (argv[2], harm, fs2) || fs1 != fs2) { std::fprintf (stderr, "could not read inputs\n"); return 1; }
    const int64_t n = (int64_t) std::min (lead.size(), harm.size());
    hprep::Settings s;
    if (argc > 4) s.variation = (uint32_t) std::atoi (argv[4]);
    if (argc > 5) s.keyRoot = std::atoi (argv[5]);
    if (argc > 6) s.scale = (hprep::Scale) std::atoi (argv[6]);
    const int threads = std::max (1u, std::thread::hardware_concurrency());
    hprep::Progress prog;
    prog.report = [] (double p, const std::string& w) { std::fprintf (stderr, "\r%s %3d%%   ", w.c_str(), (int) (p * 100)); };
    auto t0 = std::chrono::steady_clock::now();
    hprep::PitchTrack lp, hp;
    hprep::analysePitch (lead.data(), n, fs1, lp, prog, threads);
    hprep::analysePitch (harm.data(), n, fs1, hp, prog, threads);
    auto t1 = std::chrono::steady_clock::now();
    auto r = hprep::render (lead.data(), harm.data(), n, fs1, lp, hp, s, prog, threads);
    auto t2 = std::chrono::steady_clock::now();
    std::fprintf (stderr, "\n%s  pitch %.1fs, render %.1fs\n", r.message.c_str(),
                  std::chrono::duration<double> (t1 - t0).count(), std::chrono::duration<double> (t2 - t1).count());
    if (! r.ok) return 1;
    writeWav (argv[3], r.audio, fs1);
    return 0;
}

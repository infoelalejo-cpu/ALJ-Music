#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// Detector YIN (señal reducida) + desplazadores de tono por línea de retardo.
namespace alj
{
struct Shifter
{
    std::vector<float> buf = std::vector<float> (32768, 0.0f);
    int pos = 0;
    float phase = 0.0f;

    float read (float d) const
    {
        float r = (float) pos - d;
        while (r < 0) r += 32768.0f;
        const int i = (int) r;
        const float f = r - (float) i;
        return buf[i & 32767] * (1 - f) + buf[(i + 1) & 32767] * f;
    }
    float process (float x, float ratio, float window, float extra)
    {
        buf[pos] = x;
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        const float p2 = phase < 0.5f ? phase + 0.5f : phase - 0.5f;
        const float g = std::sin (3.14159265f * phase);
        const float y = read (extra + 2 + phase * window) * g * g
                      + read (extra + 2 + p2 * window) * (1 - g * g);
        pos = (pos + 1) & 32767;
        return y;
    }
};

struct Detector
{
    float rate = 12000, acc = 0, hz = 0;
    int factor = 4, count = 0, hop = 0;
    std::vector<float> data;

    void prepare (double sr)
    {
        factor = std::max (1, (int) (sr / 12000.0));
        rate = (float) sr / factor;
        data.assign (700, 0.0f);
        acc = hz = 0; count = hop = 0;
    }
    void push (float x)
    {
        acc += x;
        if (++count < factor) return;
        std::copy (data.begin() + 1, data.end(), data.begin());
        data.back() = acc / factor;
        acc = 0; count = 0;
        if (++hop >= 128) { hop = 0; analyse(); }
    }
    void analyse()
    {
        const int maxLag = std::min (180, (int) (rate / 70)), minLag = (int) (rate / 900), n = 512;
        float d[182] {}, sum = 0, energy = 0;
        for (int i = 0; i < n; ++i) energy += data[i] * data[i];
        if (energy / n < 1.0e-5f) { hz = 0; return; }
        d[0] = 1;
        for (int lag = 1; lag <= maxLag; ++lag)
        {
            float diff = 0;
            for (int i = 0; i < n; ++i) { const float e = data[i] - data[i + lag]; diff += e * e; }
            sum += diff;
            d[lag] = sum > 0 ? diff * lag / sum : 1;
        }
        for (int lag = minLag; lag < maxLag; ++lag)
            if (d[lag] < 0.15f)
            {
                while (lag + 1 < maxLag && d[lag + 1] < d[lag]) ++lag;
                const float a = d[lag - 1], b = d[lag], c = d[lag + 1], den = a - 2 * b + c;
                hz = rate / (lag + (den != 0 ? 0.5f * (a - c) / den : 0));
                return;
            }
        hz = 0;
    }
};

inline const std::vector<int>& scaleNotes (int s)
{
    static const std::vector<int> t[] { { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,8,10 }, { 0,2,3,5,7,8,11 },
                                        { 0,2,3,5,7,9,11 }, { 0,1,2,3,4,5,6,7,8,9,10,11 } };
    return t[s];
}

// Nota de la escala más cercana y, desde ella, la armonía a "steps" grados.
inline void harmonise (float midi, int key, int scale, bool track, int steps, int& snapped, int& target)
{
    const auto& s = scaleNotes (track ? scale : 4);
    const int size = (int) s.size();
    int best = 0; float dist = 100;
    for (int degree = 0; degree < size * 11; ++degree)
    {
        const int note = key + 12 * (degree / size) + s[degree % size] - 12;
        if (std::abs (note - midi) < dist) { dist = std::abs (note - midi); best = degree; snapped = note; }
    }
    if (size == 12)
    {
        const int semis[] { 0, 2, 4, 5, 7, 9, 11, 12 };
        target = snapped + (steps < 0 ? -semis[-steps] : semis[steps]);
        return;
    }
    const int d = best + steps;
    const int oct = (int) std::floor ((float) d / size);
    target = key + 12 * oct + s[d - oct * size] - 12;
}
}

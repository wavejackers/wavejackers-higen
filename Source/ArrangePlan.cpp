#include "ArrangePlan.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace hg
{
namespace
{
constexpr int gmKick = 36, gmSnare = 38, gmClap = 39, gmOhat = 46;
constexpr int kLowLimit = 52;   // E3: bas çalarken akorun bunun altına inmemesi

int trackOf (int layer) noexcept
{
    switch (layer)
    {
        case lKick: case lDrums: return kDrums;
        case lBass: return kBass;
        case lChords: return kChords;
        default: return kMelody;
    }
}
int vclamp (double v) { return (int) std::clamp (std::lround (v), 1L, 127L); }
void sortTrack (std::vector<NoteEv>& t)
{
    std::stable_sort (t.begin(), t.end(), [] (const NoteEv& a, const NoteEv& b) { return a.s < b.s || (a.s == b.s && a.n < b.n); });
}
template <typename Pred> void eraseIf (std::vector<NoteEv>& t, Pred p) { t.erase (std::remove_if (t.begin(), t.end(), p), t.end()); }
bool has (const std::vector<NoteEv>& t, double s, int note)
{
    for (auto& n : t) if (std::abs (n.s - s) < 1e-6 && n.n == note) return true;
    return false;
}
void addHit (std::vector<NoteEv>& t, double s, int note, int vel)
{
    if (has (t, s, note)) { for (auto& n : t) if (std::abs (n.s - s) < 1e-6 && n.n == note) n.v = std::max (n.v, vel); return; }
    NoteEv e; e.s = s; e.l = 1; e.n = note; e.v = vel; t.push_back (e);
}
void scaleVel (Result& S, double a, double b, double v0, double v1)
{
    if (b <= a) return;
    for (auto& tr : S.tracks)
        for (auto& n : tr)
            if (n.s >= a && n.s < b) n.v = vclamp (n.v * (v0 + (v1 - v0) * (n.s - a) / (b - a)));
}
}

bool inLayer (int track, int note, int layer) noexcept
{
    switch (layer)
    {
        case lKick: return track == kDrums && note == gmKick;
        case lDrums: return track == kDrums && note != gmKick;
        case lBass: return track == kBass;
        case lChords: return track == kChords;
        case lMelody: return track == kMelody;
        default: return false;
    }
}

Coverage coverage (const Result& loop, const Skeleton& sk)
{
    Coverage C (sk.secs.size());
    std::array<double, kNumLayers> perBar {};
    for (int L = 0; L < kNumLayers; ++L)
    {
        int c = 0; for (auto& n : loop.tracks[(size_t) trackOf (L)]) if (inLayer (trackOf (L), n.n, L)) ++c;
        perBar[(size_t) L] = loop.bars > 0 ? (double) c / loop.bars : 0.0;
    }
    for (size_t i = 0; i < sk.secs.size(); ++i)
    {
        const auto& x = sk.secs[i]; const double a = x.bar * 16.0, b = (x.bar + x.bars) * 16.0;
        for (int L = 0; L < kNumLayers; ++L)
        {
            if (perBar[(size_t) L] <= 0) { C[i][(size_t) L] = -1; continue; }
            int c = 0; for (auto& n : sk.song.tracks[(size_t) trackOf (L)]) if (n.s >= a && n.s < b && inLayer (trackOf (L), n.n, L)) ++c;
            C[i][(size_t) L] = (float) std::clamp (c / (perBar[(size_t) L] * x.bars), 0.0, 1.0);
        }
    }
    return C;
}

void applyPlan (const Result& loop, Skeleton& sk, const ArrPlan& plan)
{
    auto& S = sk.song;
    const int Lb = loop.bars;
    // ---- 1) bölüm × enstrüman
    for (int i = 0; i < (int) sk.secs.size(); ++i)
    {
        const auto& x = sk.secs[(size_t) i];
        const double a = x.bar * 16.0, b = (x.bar + x.bars) * 16.0;
        for (int L = 0; L < kNumLayers; ++L)
        {
            const int st = plan.at (i, L); if (st == stAuto) continue;
            const int t = trackOf (L); auto& tr = S.tracks[(size_t) t];
            eraseIf (tr, [&] (const NoteEv& n) { return n.s >= a && n.s < b && inLayer (t, n.n, L); });
            if (st == stOn && Lb > 0)
                for (int bi = 0; bi < x.bars; ++bi)
                {
                    const int src = bi % Lb; const double shift = (x.bar + bi - src) * 16.0;
                    for (auto n : loop.tracks[(size_t) t])
                        if (inLayer (t, n.n, L) && (int) std::floor (n.s / 16) == src) { n.s += shift; n.l = std::min (n.l, b - n.s); tr.push_back (n); }
                }
        }
    }
    // ---- 2) geçişler
    if (plan.trans)
    {
        bool loopSnare = false; for (auto& n : loop.tracks[kDrums]) if (n.n == gmSnare) loopSnare = true;
        auto& D = S.tracks[kDrums];
        for (int i = 0; i < (int) sk.secs.size(); ++i)
        {
            const auto& x = sk.secs[(size_t) i];
            const juce::String pk = i > 0 ? sk.secs[(size_t) i - 1].kind : juce::String();
            const double a = x.bar * 16.0, b = (x.bar + x.bars) * 16.0;
            const bool main = x.kind == "drop" || x.kind == "groove", pmain = pk == "drop" || pk == "groove";
            const bool kickOn = plan.at (i, lKick) != stOff, drumsOn = plan.at (i, lDrums) != stOff;
            if (main && (pk == "build" || pk == "break"))
            {   // drop öncesi yarım ölçü boşluk: kick ve bas susar, drop'un ilk vuruşu daha güçlü gelir
                eraseIf (D, [&] (const NoteEv& n) { return n.n == gmKick && n.s >= a - 8 && n.s < a; });
                eraseIf (S.tracks[kBass], [&] (const NoteEv& n) { return n.s >= a - 8 && n.s < a; });
                for (auto& n : S.tracks[kBass]) if (n.s < a - 8 && n.s + n.l > a - 8) n.l = std::max (.25, a - 8 - n.s);
                if (kickOn) addHit (D, a, gmKick, 124);
                if (drumsOn) { addHit (D, a, gmOhat, 118); addHit (D, a, gmClap, 104); }
            }
            if (x.kind == "break" && pmain && x.bar > 0 && plan.at (i - 1, lDrums) != stOff)
            {   // breakdown öncesi son vuruşta artan fill
                const int note = loopSnare ? gmSnare : gmClap;
                for (int k = 0; k < 4; ++k) addHit (D, a - 4 + k, note, 70 + 12 * k);
            }
            if (x.kind == "build") scaleVel (S, a, b, .78, 1.0);
            if (x.kind == "outro" && x.bars >= 4) scaleVel (S, a, b, 1.0, .62);
            if (x.kind == "intro" && i == 0 && x.bars >= 8) scaleVel (S, a, std::min (b, a + 8 * 16.0), .74, 1.0);
        }
    }
    for (auto& tr : S.tracks) sortTrack (tr);
    // ---- 3) temiz miks
    if (plan.clean)
    {
        const int bars = S.bars;
        std::vector<char> bassBar ((size_t) std::max (0, bars), 0), melBar ((size_t) std::max (0, bars), 0);
        for (auto& n : S.tracks[kBass]) { const int bb = (int) std::floor (n.s / 16); if (bb >= 0 && bb < bars) bassBar[(size_t) bb] = 1; }
        std::vector<std::vector<const NoteEv*>> mel ((size_t) std::max (0, bars));
        for (auto& n : S.tracks[kMelody])
        {
            const int b0 = (int) std::floor (n.s / 16), b1 = (int) std::floor ((n.s + n.l - 1e-6) / 16);
            for (int bb = std::max (0, b0); bb <= std::min (bars - 1, b1); ++bb) { mel[(size_t) bb].push_back (&n); melBar[(size_t) bb] = 1; }
        }
        auto& C = S.tracks[kChords];
        std::map<long long, int> perOnset; for (auto& n : C) ++perOnset[std::llround (n.s * 64)];
        std::vector<char> drop (C.size(), 0);
        for (size_t k = 0; k < C.size(); ++k)
        {
            auto& n = C[k]; const int bb = (int) std::floor (n.s / 16); if (bb < 0 || bb >= bars) continue;
            int& left = perOnset[std::llround (n.s * 64)];
            // alt frekans: bas çalan ölçüde akorun alt notası yukarı çıkar ya da (akor dolu kalıyorsa) düşer
            if (bassBar[(size_t) bb] && n.n < kLowLimit)
            {
                if (left >= 4) { drop[k] = 1; --left; continue; }
                while (n.n < kLowLimit) n.n += 12;
            }
            // melodi ile yarım/tam ton sürtünme: akor notası düşer ya da bir oktav iner
            for (auto* m : mel[(size_t) bb])
            {
                if (! (m->s < n.s + n.l && m->s + m->l > n.s)) continue;
                const int d = std::abs (m->n - n.n);
                if (d == 0 || d == 1 || d == 2)
                {
                    if (left >= 3) { drop[k] = 1; --left; }
                    else if (n.n - 12 >= kLowLimit) n.n -= 12;
                    break;
                }
            }
            if (! drop[k] && melBar[(size_t) bb]) n.v = vclamp (n.v * .9);   // melodi varken akor bir adım geride
        }
        std::vector<NoteEv> keep; keep.reserve (C.size());
        for (size_t k = 0; k < C.size(); ++k) if (! drop[k]) keep.push_back (C[k]);
        // aynı anda aynı nota iki kez çalmasın (oktav kaydırma sonrası)
        sortTrack (keep);
        keep.erase (std::unique (keep.begin(), keep.end(), [] (const NoteEv& x, const NoteEv& y) { return std::abs (x.s - y.s) < 1e-6 && x.n == y.n; }), keep.end());
        C = std::move (keep);
        // bas: üst üste binen notalar kısalır (alt frekansta tek nota)
        auto& B = S.tracks[kBass];
        for (size_t k = 0; k + 1 < B.size(); ++k)
        {
            size_t j = k + 1; while (j < B.size() && B[j].s - B[k].s < 1e-6) ++j;
            if (j < B.size() && B[k].s + B[k].l > B[j].s) B[k].l = std::max (.25, B[j].s - B[k].s);
        }
    }
}
}

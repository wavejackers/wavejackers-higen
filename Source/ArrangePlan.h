// Aranje planı: iskeletin ürettiği tam parçanın üzerine uygulanır (web ile birebir olan hg::skeleton değişmez).
//  1) Bölüm × enstrüman tablosu: her bölümde her katman Oto (iskelet kuralı), Açık (tam çalar) ya da Kapalı.
//  2) Temiz miks: aynı anda çalan seslerin birbirini örtmesini önler (alt frekansta tek kaynak, melodiyle
//     yarım/tam ton sürtünen akor notaları, üst üste binen bas notaları, melodi varken akor biraz geride).
//  3) Geçişler: drop öncesi kick boşluğu, drop girişinde vuruş, breakdown öncesi fill, build boyunca
//     yükselen şiddet, outro'da azalan şiddet.
#pragma once
#include <array>
#include <vector>
#include "Generator.h"

namespace hg
{
enum ArrLayer { lKick, lDrums, lBass, lChords, lMelody, kNumLayers };
enum ArrState : int8_t { stAuto = 0, stOn = 1, stOff = 2 };

struct ArrPlan
{
    std::vector<std::array<int8_t, kNumLayers>> lay;   // bölüm başına katman durumu (eksik bölümler Oto)
    bool clean = true, trans = true;
    int at (int sec, int layer) const noexcept
    {
        return sec >= 0 && sec < (int) lay.size() && layer >= 0 && layer < kNumLayers ? lay[(size_t) sec][(size_t) layer] : stAuto;
    }
    bool anyOverride() const noexcept { for (auto& r : lay) for (auto x : r) if (x != stAuto) return true; return false; }
};

// Oto durumda katmanın bölümde ne kadar çaldığı (0..1, döngüdeki yoğunluğa göre); döngüde katman yoksa -1
using Coverage = std::vector<std::array<float, kNumLayers>>;
Coverage coverage (const Result& loop, const Skeleton& sk);

// Planı iskeletin şarkısına uygular (sk.song değişir). loop: iskeletin kurulduğu döngü.
void applyPlan (const Result& loop, Skeleton& sk, const ArrPlan& plan);

bool inLayer (int track, int note, int layer) noexcept;   // nota bu katmana mı ait
}

#pragma once

#include "GameScreen.h"
#include "Rules.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

namespace ng
{
    namespace
    {
        struct Rgba
        {
            Uint8 r, g, b, a;
        };

        // Palette
        inline constexpr Rgba kBg{16, 18, 26, 255};
        inline constexpr Rgba kPanel{26, 29, 42, 255};
        inline constexpr Rgba kPanelHi{36, 40, 56, 255};
        inline constexpr Rgba kGridCell{34, 38, 54, 255};
        inline constexpr Rgba kText{236, 239, 248, 255};
        inline constexpr Rgba kTextDim{140, 148, 172, 255};
        inline constexpr Rgba kP1{64, 140, 255, 255};
        inline constexpr Rgba kP1Dark{30, 80, 180, 255};
        inline constexpr Rgba kP2{255, 92, 108, 255};
        inline constexpr Rgba kP2Dark{180, 44, 64, 255};
        inline constexpr Rgba kP3{70, 210, 140, 255};
        inline constexpr Rgba kP3Dark{30, 145, 95, 255};
        inline constexpr Rgba kP4{245, 195, 65, 255};
        inline constexpr Rgba kP4Dark{175, 125, 25, 255};
        inline constexpr Rgba kHint{255, 236, 130, 95};
        inline constexpr Rgba kGood{80, 220, 140, 255};
        inline constexpr Rgba kCard{28, 32, 48, 255};
        inline constexpr Rgba kIllegal{255, 80, 80, 140};

        // Mise en page HUD et temporisations IA
        inline constexpr float kHudHeight = 160.f;
        inline constexpr float kCardY = 6.f;
        inline constexpr float kCardH = 52.f;
        inline constexpr float kMargin = 12.f;
        inline constexpr float kCardGap = 12.f;
        inline constexpr float kStatusY = 122.f;
        inline constexpr float kStatusH = 28.f;
        inline constexpr int kAiThinkMs = 700;
        inline constexpr Uint64 kEasyDelayMs = 350;

        inline void setColor(SDL_Renderer *r, Rgba c)
        {
            SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
        }

        inline Rgba withAlpha(Rgba c, Uint8 a) { return Rgba{c.r, c.g, c.b, a}; }
        
        inline Rgba playerColor(Player p)
        {
            switch (p)
            {
            case Player::One:
                return kP1;
            case Player::Two:
                return kP2;
            case Player::Three:
                return kP3;
            case Player::Four:
                return kP4;
            }
            return kP1;
        }
    } // namespace
} // namespace ng

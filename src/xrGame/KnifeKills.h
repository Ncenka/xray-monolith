#pragma once

#include "../xrCore/xrCore.h"
#include "BodyMotion.h"

class CInifile;

// The data needed to select and time a paired stealth knife animation.
// This deliberately contains no wound, gore, blood or particle data.
class KnifeKills
{
public:
    enum class Side : u8 { Behind, Front, Left, Right };
    enum class Man : u8 { Calm, Alert, Low, Count };

    struct Blow
    {
        float enters = 0.f;
        float leaves = 0.f;
    };

    struct Definition
    {
        shared_str name;
        shared_str player_motion;
        shared_str hands_clip;
        shared_str npc_motion;
        Side side = Side::Behind;
        u8 men = 0;
        float distance = 0.f;
        float lets_go = 0.f;
        float duration = 0.f;
        xr_vector<Blow> blows;
        BodyMotion motion;

        bool Fits(Side from, Man how) const
        {
            return side == from && (men & (1u << u32(how))) != 0;
        }
    };

    KnifeKills() = default;

    static Side SideOf(const Fvector& ahead, const Fvector& way);
    bool Load(const CInifile& settings);
    xr_vector<const Definition*> Choose(Side side, Man man, float chance) const;
    void Played(const Definition* definition);

    bool Enabled() const { return m_enabled && !m_kills.empty(); }
    const xr_vector<Definition>& Definitions() const { return m_kills; }

    shared_str hands;
    shared_str men_clips;
    float reach = 0.f;
    float aside = 0.f;
    float steps = 0.f;
    float comes_in = 0.f;
    float low_neck = 0.f;
    float lying_neck = 0.f;
    float power = 0.f;
    float impulse = 0.f;

private:
    bool LoadDefinition(const CInifile& settings, pcstr section, Definition& definition) const;

    bool m_enabled = false;
    xr_vector<Definition> m_kills;
    const Definition* m_last = nullptr;
};

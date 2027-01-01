#include "stdafx.h"

#include "KnifeKills.h"
#include "../xrCore/xr_ini.h"

#include <algorithm>
#include <cstdlib>

namespace
{
constexpr pcstr common_section = "knife_kills";
constexpr pcstr side_names[] = {"behind", "front", "left", "right"};
constexpr pcstr man_names[] = {"calm", "alert", "low"};

int side_index(pcstr name)
{
    for (u32 i = 0; i < sizeof(side_names) / sizeof(side_names[0]); ++i)
        if (xr_strcmp(side_names[i], name) == 0)
            return int(i);
    return -1;
}

int man_index(pcstr name)
{
    for (u32 i = 0; i < sizeof(man_names) / sizeof(man_names[0]); ++i)
        if (xr_strcmp(man_names[i], name) == 0)
            return int(i);
    return -1;
}

xr_vector<float> read_float_list(pcstr values)
{
    xr_vector<float> result;
    if (!values || !*values)
        return result;

    string128 item;
    const int count = _GetItemCount(values);
    result.reserve(count);
    for (int i = 0; i < count; ++i)
    {
        const pcstr token = _GetItem(values, i, item);
        char* end = nullptr;
        const float value = std::strtof(token, &end);
        if (end == token || (end && *end))
            return {};
        result.push_back(value);
    }
    return result;
}

bool is_sorted_by_entry(const xr_vector<KnifeKills::Blow>& blows)
{
    for (size_t i = 1; i < blows.size(); ++i)
        if (blows[i].enters < blows[i - 1].enters)
            return false;
    return true;
}
} // namespace

KnifeKills::Side KnifeKills::SideOf(const Fvector& ahead, const Fvector& way)
{
    const float along = ahead.dotproduct(way);
    const float across = ahead.z * way.x - ahead.x * way.z;
    if (std::abs(along) >= std::abs(across))
        return along > 0.f ? Side::Behind : Side::Front;
    return across > 0.f ? Side::Left : Side::Right;
}

bool KnifeKills::LoadDefinition(const CInifile& settings, pcstr section, Definition& definition) const
{
    if (!settings.section_exist(section) || !definition.motion.Load(settings, section) ||
        !settings.line_exist(section, "side") ||
        !settings.line_exist(section, "man") ||
        !settings.line_exist(section, "distance") ||
        !settings.line_exist(section, "enters") ||
        !settings.line_exist(section, "leaves") ||
        !settings.line_exist(section, "lets_go"))
    {
        Msg("! [knife] sequence '%s' is incomplete", section);
        return false;
    }

    const int side = side_index(settings.r_string(section, "side"));
    if (side < 0)
    {
        Msg("! [knife] sequence '%s' has an unknown side", section);
        return false;
    }

    definition.side = Side(side);
    definition.name = section;
    definition.npc_motion = section;

    string128 motion_name;
    pcstr suffix = section;
    if (xr_strncmp(section, "knife_", 6) == 0)
        suffix += 6;
    strconcat(sizeof(motion_name), motion_name, "anm_", suffix);
    definition.player_motion = motion_name;
    if (!hands || !settings.section_exist(hands) || !settings.line_exist(hands, motion_name))
    {
        Msg("! [knife] sequence '%s' has no hands motion alias '%s'", section, motion_name);
        return false;
    }
    definition.hands_clip = settings.r_string(hands, motion_name);

    const pcstr men = settings.r_string(section, "man");
    string128 man;
    for (int i = 0, count = _GetItemCount(men); i < count; ++i)
    {
        const int index = man_index(_GetItem(men, i, man));
        if (index >= 0)
            definition.men |= u8(1u << index);
    }

    const xr_vector<float> enters = read_float_list(settings.r_string(section, "enters"));
    const xr_vector<float> leaves = read_float_list(settings.r_string(section, "leaves"));
    if (enters.empty() || enters.size() != leaves.size())
    {
        Msg("! [knife] sequence '%s' has mismatched or empty enter/leave timings", section);
        return false;
    }

    definition.blows.clear();
    definition.blows.reserve(enters.size());
    for (size_t i = 0; i < enters.size(); ++i)
        definition.blows.push_back({enters[i], leaves[i]});

    definition.distance = settings.r_float(section, "distance");
    definition.lets_go = settings.r_float(section, "lets_go");
    definition.duration = definition.motion.Seconds();

    if (!definition.men || definition.distance <= 0.f || definition.lets_go <= 0.f ||
        definition.duration < definition.lets_go || !is_sorted_by_entry(definition.blows))
    {
        Msg("! [knife] sequence '%s' failed basic validation", section);
        return false;
    }

    for (const Blow& blow : definition.blows)
    {
        if (blow.enters < 0.f || blow.enters > blow.leaves || blow.leaves > definition.lets_go)
        {
            Msg("! [knife] sequence '%s' has an invalid strike timing", section);
            return false;
        }
    }
    return true;
}

bool KnifeKills::Load(const CInifile& settings)
{
    m_enabled = false;
    m_kills.clear();
    m_last = nullptr;
    hands = nullptr;
    men_clips = nullptr;
    reach = aside = steps = comes_in = low_neck = lying_neck = power = impulse = 0.f;

    if (!settings.section_exist(common_section) ||
        !settings.line_exist(common_section, "enabled") ||
        !settings.r_bool(common_section, "enabled"))
        return false;

    m_enabled = true;
    if (settings.line_exist(common_section, "hands"))
        hands = settings.r_string(common_section, "hands");
    if (settings.line_exist(common_section, "men"))
        men_clips = settings.r_string(common_section, "men");
    if (settings.line_exist(common_section, "reach"))
        reach = settings.r_float(common_section, "reach");
    if (settings.line_exist(common_section, "aside"))
        aside = deg2rad(settings.r_float(common_section, "aside"));
    if (settings.line_exist(common_section, "steps"))
        steps = settings.r_float(common_section, "steps");
    if (settings.line_exist(common_section, "comes_in"))
        comes_in = settings.r_float(common_section, "comes_in");
    if (settings.line_exist(common_section, "low_neck"))
        low_neck = settings.r_float(common_section, "low_neck");
    if (settings.line_exist(common_section, "lying_neck"))
        lying_neck = settings.r_float(common_section, "lying_neck");
    if (settings.line_exist(common_section, "power"))
        power = settings.r_float(common_section, "power");
    if (settings.line_exist(common_section, "impulse"))
        impulse = settings.r_float(common_section, "impulse");

    if (!settings.line_exist(common_section, "kills"))
        return false;

    string128 section;
    const pcstr names = settings.r_string(common_section, "kills");
    for (int i = 0, count = _GetItemCount(names); i < count; ++i)
    {
        Definition definition;
        if (LoadDefinition(settings, _GetItem(names, i, section), definition))
            m_kills.push_back(std::move(definition));
    }

    if (m_kills.empty())
        Msg("! [knife] stealth knife kills are enabled, but no valid sequences were loaded");
    return !m_kills.empty();
}

xr_vector<const KnifeKills::Definition*> KnifeKills::Choose(Side side, Man man, float chance) const
{
    xr_vector<const Definition*> fit;
    for (const Definition& definition : m_kills)
        if (&definition != m_last && definition.Fits(side, man))
            fit.push_back(&definition);

    if (!fit.empty())
    {
        const float bounded = clampr(chance, 0.f, 1.f);
        const size_t offset = _min(size_t(bounded * float(fit.size())), fit.size() - 1);
        std::rotate(fit.begin(), fit.begin() + offset, fit.end());
    }

    if (m_last && m_last->Fits(side, man))
        fit.push_back(m_last);
    return fit;
}

void KnifeKills::Played(const Definition* definition)
{
    m_last = definition;
}

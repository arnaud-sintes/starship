#pragma once

#include <map>

#include "EnergyShield.h"
#include "LightField.h"
#include "PostProcess.h"
#include "Wreckage.h"
#include "World.h"


// --------------
// What the battle leaves in the eye and never in the game: sparks, embers, smoke, debris, the wreckage, flashes of light, shockwaves bending the
// picture, and the camera (shake, punch, cinema bars, white-out). Watches the world after each tick and lives at the same pace;
// nothing here ever feeds back into the simulation.
class Effects
{
public:
    explicit Effects( const Dimension_ui & _screenDimension );

public:
    void Update( const World & _world ); // once per simulated tick
    void Rest(); // once per tick while the world is frozen: the camera settles down
    void Drift( const World & _world ); // same, but what floats around goes on living (jumps, entrances)
    void Arrive( const World & _world ); // out of a jump: nothing is left of the place before, and the space rings around the ship
    bool BossAppeared() const { return m_bossAppeared; } // during the last tick
    void Reset(); // a new world

    struct Particle
    {
        enum class eKind
        {
            spark,  // fast, stretched by its speed
            ember,  // slow, flickering
            smoke,  // hot at first, then only visible by the light it gets
            debris, // a dark tumbling splinter
            flare,  // the burst of light at the heart of an explosion
        };
        eKind kind{ eKind::spark };
        Vector position, momentum;
        double drag{ 1 };
        double age{ 0 }, life{ 1 };
        double size{ 1 };
        double heat{ 0 };  // light emitted when young
        double angle{ 0 }, spin{ 0 };
        double seed{ 0 };
        Color_d color;     // of the light it emits
    };
    const std::vector< Particle > & Particles() const { return m_particles; }
    const Wreckage & Remains() const { return m_wreckage; }

    struct Flash // a short light, in the world
    {
        Vector position;
        Color_d color;
        double intensity{ 0 }, radius{ 0 };
        double age{ 0 }, life{ 1 };
    };
    const std::vector< Flash > & Flashes() const { return m_flashes; }

    struct Wave // a shockwave bending the picture, in the world
    {
        Vector position;
        double reach{ 0 }, strength{ 0 };
        double age{ 0 }, life{ 1 };
    };
    const std::vector< Wave > & Waves() const { return m_waves; }

    std::vector< EnergyShield::Ripple > ShieldRipples( const double _subTick ) const;
    double ShieldPresence() const { return m_shieldPresence; } // the bubble opening and closing

    void Direct( PostProcess::Look & _look ) const; // the camera and the mood of the moment

private:
    void _Add( const Particle & _particle );
    void _Explode( const World::Explosion & _explosion );
    void _Blast( const World::Blast & _blast );
    void _BreakApart( const World & _world ); // what was destroyed, and the armor plates torn off by the hits
    void _Smoke( const Vector & _position, const Vector & _momentum, const double _size, const double _life, const double _heat, const Color_d & _color );
    void _Shake( const double _strength, const Vector & _position );
    void _Live( const World & _world );
    void _SettleCamera();

private:
    const double m_reach; // what happens farther from the ship is not worth a particle
    std::vector< Particle > m_particles;
    Wreckage m_wreckage;
    std::map< unsigned long long, int > m_lostPlates; // by rocket id: what is already missing from the armors
    std::vector< Flash > m_flashes;
    std::vector< Wave > m_waves;
    std::vector< EnergyShield::Ripple > m_ripples;
    int m_budget{ 0 };       // particles still allowed during this tick
    size_t m_smokeCount{ 0 };
    Vector m_shipPosition;
    double m_shipShield{ -1 };
    double m_shieldPresence{ 0 };
    unsigned long long m_bossId{ 0 };
    bool m_bossAppeared{ false };

    double m_time{ 0 };
    double m_trauma{ 0 };     // [ 0, 1 ] how shaken the camera is
    double m_punch{ 0 };      // zoom kick
    double m_split{ 0 };      // color aberration kick
    double m_bars{ 0 };
    int m_barsTicks{ 0 };
    double m_whiteOut{ 0 };
    double m_danger{ 0 };
    double m_drain{ 0 };      // the colors leaving when the ship is lost
};

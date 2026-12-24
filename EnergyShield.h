#pragma once

#include "Gpu.h"


// --------------
// The plasma shield: a bubble of hexagonal cells, brighter toward its silhouette, crossed by the pulse that really stops things
// (its radius is the one of the simulation) and rippling from where it is hit.
class EnergyShield
{
public:
    EnergyShield();

public:
    struct Ripple
    {
        double angle{ 0 }; // where the bubble was hit, seen from its center
        double age{ 0 };   // [ 0, 1 ]
    };
    static constexpr size_t maxRipples{ 8 };

    // _radius: of the whole bubble; _pulse: where the pulse is, [ 0, 1 ] of the radius; _presence: [ 0, 1 ], opening and closing
    void Draw( const Vector & _screen, const Vector & _center, const double _radius, const double _pulse, const double _presence, const double _seconds, const std::vector< Ripple > & _ripples ) const;

private:
    const ShaderProgram m_program;
};

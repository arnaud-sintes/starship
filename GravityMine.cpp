#include "GravityMine.h"


void GravityMine::Update()
{
    grow += 0.08;
    spin += 0.025;
    dynamic.radius = 13 + std::sin( grow ) * 1.5;
}


Vector GravityMine::Attraction( const Vector & _attracted ) const
{
    const auto direction{ position - _attracted };
    const auto distanceSquared{ direction.DistanceSquared() };
    if( distanceSquared >= pullRange * pullRange || distanceSquared < 1 )
        return {};
    const auto falloff{ 1.0 - distanceSquared / ( pullRange * pullRange ) };
    return direction * ( pullStrength * falloff / std::sqrt( distanceSquared ) );
}

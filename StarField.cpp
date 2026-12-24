#include "StarField.h"


StarField::StarField( const Dimension_ui & _dimension )
    : m_dimension{ _dimension }
    , m_rnd{ m_rndDev() }
    , m_maxDimension{ ( m_dimension.width > m_dimension.height ? m_dimension.width : m_dimension.height ) + 200 } // margin
    , m_rndPos{ 0, static_cast< unsigned int >( m_maxDimension ) }
{
    const std::vector< Layer > layers{
        // d     speed   color        radius
        // the densest sky (density 1), the stages draw a share of it:
        { 3200,  1,  2,  0.25, 0.5,   0.5,  0.75 },
        { 800,   3,  5,  0.25, 0.75,  0.75, 1    },
        { 240,   5,  8,  0.5,  0.75,  1,    1.5  },
        { 40,    8, 21,  0.5,  1,     1.5,  2    },
    };
    size_t total{ 0 };
    for( const auto & layer : layers )
        total += layer.density;
    m_field.reserve( total );
    for( const auto & layer : layers )
        for( int d{ 0 }; d < layer.density; d++ ) {
            const double x{ static_cast< double >( m_rndPos( m_rnd ) ) };
            const double y{ static_cast< double >( m_rndPos( m_rnd ) ) };
            std::uniform_int_distribution< std::mt19937::result_type > speed{ static_cast< unsigned int >( layer.speedMin * 100 ), static_cast< unsigned int >( layer.speedMax * 100 ) };
            std::uniform_int_distribution< std::mt19937::result_type > color{ static_cast< unsigned int >( layer.colorMin * 100 ), static_cast< unsigned int >( layer.colorMax * 100 ) };
            std::uniform_int_distribution< std::mt19937::result_type > radius{ static_cast< unsigned int >( layer.radiusMin * 100 ), static_cast< unsigned int >( layer.radiusMax * 100 ) };
            m_field.emplace_back( Star{ x, y,
                static_cast< double >( speed( m_rnd ) ) / 100,
                static_cast< double >( color( m_rnd ) ) / 100,
                static_cast< double >( radius( m_rnd ) ) / 100,
                static_cast< double >( m_rndPos( m_rnd ) ) / static_cast< double >( m_maxDimension + 1 ) } );
        }
}


void StarField::Draw( SpriteBatch & _sprites, const Vector & _speed, const double _seconds, const Sky & _sky )
{
    const double hzSpeedFactor{ 0.1 };
    const Vector middle{ static_cast< double >( m_maxDimension >> 1 ), static_cast< double >( m_maxDimension >> 1 ) };
    // the sky thickens or thins out progressively, star by star:
    constexpr double densityStep{ 0.002 };
    const auto travel{ _speed.Distance() * hzSpeedFactor };
    const auto heading{ travel > 0 ? std::atan2( _speed.v, _speed.u ) : 0.0 };
    m_density += std::clamp( m_targetDensity - m_density, -densityStep, densityStep );
    for( auto & star : m_field ) {
        const auto place{ _sky.center + ( Vector{ star.x, star.y } - middle ) * _sky.scale };
        if( star.rank < m_density && ( place - _sky.hidden ).DistanceSquared() > _sky.hiddenRadius * _sky.hiddenRadius ) {
            // stretched along the motion, the closest stars the most; a few are warm, the big ones twinkle:
            const auto blur{ travel * star.speed * 0.5 * _sky.scale };
            const auto size{ ( star.radius * 1.5 + 0.35 ) * _sky.scale };
            const auto hue{ std::fmod( star.rank * 97, 1.0 ) };
            const Color_d color{ hue < 0.12 ? Color_d{ 1, 0.72, 0.5 } : ( hue < 0.3 ? Color_d{ 0.95, 0.95, 1 } : Color_d{ 0.55 + 0.35 * star.c, 0.65 + 0.3 * star.c, 1 } ) };
            const auto twinkle{ star.radius >= 1 ? 1 + 0.25 * std::sin( _seconds * ( 1.5 + hue * 3 ) + star.rank * 600 ) : 1.0 };
            _sprites.Light( SpriteBatch::eShape::glow, place, { size + blur, size }, heading, color, ( 0.35 + star.c * 1.15 ) * twinkle * _sky.light * size / ( size + blur * 0.6 ) );
            if( star.radius > 1.8 && hue < 0.75 && blur < 40 ) // the closest ones flare in the lens
                _sprites.Light( SpriteBatch::eShape::flare, place, Vector{ star.radius * 9, star.radius * 9 } * _sky.scale, 0, color, 0.35 * star.c * twinkle );
        }
        star.x += ( -star.speed * ( _speed.u * hzSpeedFactor ) );
        star.y += ( -star.speed * ( _speed.v * hzSpeedFactor ) );
        if( _speed.u < 0 && star.x >= m_maxDimension ) { star.x = 0; star.y = m_rndPos( m_rnd ); }
        if( _speed.u > 0 && star.x < 0 ) { star.x = static_cast< double >( m_maxDimension - 1 ); star.y = m_rndPos( m_rnd ); }
        if( _speed.v < 0 && star.y >= m_maxDimension ) { star.y = 0; star.x = m_rndPos( m_rnd ); }
        if( _speed.v > 0 && star.y < 0 ) { star.y = static_cast< double >( m_maxDimension - 1 ); star.x = m_rndPos( m_rnd ); }
    }
}

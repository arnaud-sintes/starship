#include "LightField.h"


namespace
{
    double Strength( const Color_d & _color )
    {
        return std::max( { _color.r, _color.g, _color.b } );
    }
}


void LightField::Clear( const Vector & _screen )
{
    m_screen = _screen;
    m_lights.clear();
    m_occluders.clear();
}


void LightField::Add( const Vector & _position, const Color_d & _color, const double _intensity, const double _radius, const double _merge, const double _height )
{
    if( _intensity <= 0 || _radius <= 0 )
        return;
    // off the screen, nothing of its glow would be seen:
    if( _position.u < -_radius || _position.v < -_radius || _position.u > m_screen.u + _radius || _position.v > m_screen.v + _radius )
        return;
    const Color_d color{ _color.r * _intensity, _color.g * _intensity, _color.b * _intensity };
    if( _merge > 0 )
        for( auto & light : m_lights )
            if( light.height == _height && ( light.position - _position ).DistanceSquared() < _merge * _merge ) {
                // the swarm gets brighter, slower and slower
                const auto strength{ Strength( light.color ) }, added{ Strength( color ) };
                const auto weight{ added / std::max( strength + added, 1e-6 ) };
                const auto gain{ 1 / ( 1 + strength ) };
                light.position += ( _position - light.position ) * weight;
                light.color = { light.color.r + color.r * gain, light.color.g + color.g * gain, light.color.b + color.b * gain };
                light.radius = std::max( light.radius, _radius );
                return;
            }
    m_lights.emplace_back( Light{ _position, color, _radius, _height } );
}


void LightField::Select()
{
    if( m_lights.size() <= maxLights )
        return;
    const auto weight{ []( const Light & _light ) { return Strength( _light.color ) * _light.radius; } };
    std::ranges::nth_element( m_lights, m_lights.begin() + maxLights, [ & ]( const Light & _a, const Light & _b ) { return weight( _a ) > weight( _b ); } );
    m_lights.resize( maxLights );
}


double LightField::Falloff( const double _distanceSquared, const double _radius )
{
    const auto ratio{ _distanceSquared / ( _radius * _radius ) };
    if( ratio >= 1 )
        return 0;
    return ( 1 - ratio ) * ( 1 - ratio ) / ( 1 + 6 * ratio );
}


std::vector< LightField::Light > LightField::Around( const Vector & _position, const double _extent ) const
{
    std::vector< Light > around;
    for( const auto & light : m_lights ) {
        const auto path{ light.position - _position };
        const auto distanceSquared{ path.DistanceSquared() };
        const auto reach{ light.radius + _extent };
        if( distanceSquared >= reach * reach )
            continue;
        double visible{ 1 };
        for( const auto & occluder : m_occluders ) { // the closest point of the path to the center of the occluder
            if( distanceSquared < 1 || ( occluder.position - light.position ).DistanceSquared() < occluder.radius * occluder.radius )
                continue;
            const auto along{ std::clamp( ( occluder.position - _position ).DotProd( path ) / distanceSquared, 0.0, 1.0 ) };
            const auto distance{ ( _position + path * along - occluder.position ).Distance() };
            visible *= std::clamp( ( distance / occluder.radius - 0.8 ) / 0.4, 0.0, 1.0 );
        }
        if( visible <= 0 )
            continue;
        auto & kept{ around.emplace_back( light ) };
        kept.color = { light.color.r * visible, light.color.g * visible, light.color.b * visible };
    }
    return around;
}


Color_d LightField::Shade( const std::vector< Light > & _lights, const Vector3 & _point, const Vector3 & _normal )
{
    Color_d received{ 0, 0, 0 };
    for( const auto & light : _lights ) {
        const Vector3 path{ light.position.u - _point.x, light.position.v - _point.y, light.height - _point.z };
        const auto falloff{ Falloff( path.x * path.x + path.y * path.y, light.radius ) };
        if( falloff <= 0 )
            continue;
        const auto facing{ std::max( _normal.DotProd( path.Normalized() ), 0.0 ) * falloff };
        received = { received.r + light.color.r * facing, received.g + light.color.g * facing, received.b + light.color.b * facing };
    }
    return received;
}


Color_d LightField::At( const Vector & _position ) const
{
    Color_d received{ 0, 0, 0 };
    for( const auto & light : m_lights ) {
        const auto falloff{ Falloff( ( light.position - _position ).DistanceSquared(), light.radius ) };
        received = { received.r + light.color.r * falloff, received.g + light.color.g * falloff, received.b + light.color.b * falloff };
    }
    return received;
}


std::vector< ShaderProgram::Float4 > LightField::Positions() const
{
    std::vector< ShaderProgram::Float4 > positions;
    for( const auto & light : m_lights )
        positions.emplace_back( ShaderProgram::Float4{ static_cast< float >( light.position.u ), static_cast< float >( light.position.v ), static_cast< float >( light.radius ), static_cast< float >( light.height ) } );
    return positions;
}


std::vector< ShaderProgram::Float4 > LightField::Colors() const
{
    std::vector< ShaderProgram::Float4 > colors;
    for( const auto & light : m_lights )
        colors.emplace_back( ShaderProgram::Float4{ static_cast< float >( light.color.r ), static_cast< float >( light.color.g ), static_cast< float >( light.color.b ), 0.0f } );
    return colors;
}

#pragma once

#include "Gpu.h"


// --------------
// The lights of a frame, in screen space (logical units): lasers, blasts, engines, slugs, shields, cores... all of them emit here,
// and everything that can be lit asks: the gas, the planets and the smoke on the GPU, the 3D meshes and the hulls on the CPU.
// Drawing only, rebuilt for every frame.
class LightField
{
public:
    struct Light
    {
        Vector position;
        Color_d color;       // already scaled by the intensity, may go far above 1
        double radius{ 0 };  // nothing beyond
        double height{ 60 }; // above the plane of the game, toward the viewer
    };
    struct Occluder
    {
        Vector position;
        double radius{ 0 };
    };
    static constexpr size_t maxLights{ 32 }; // as many as the shaders take

public:
    void Clear( const Vector & _screen );
    // lights of a same swarm (laser beams, sparks...) closer than _merge melt into one: a volley costs a few lights, not a hundred
    void Add( const Vector & _position, const Color_d & _color, const double _intensity, const double _radius, const double _merge = 0, const double _height = 60 );
    void AddOccluder( const Vector & _position, const double _radius ) { m_occluders.emplace_back( Occluder{ _position, _radius } ); }
    void Select(); // once everything is in: keeps the lights that matter most on the screen

    // the lights reaching an object of a given extent, dimmed when an occluder stands in between: to be used with Shade
    std::vector< Light > Around( const Vector & _position, const double _extent ) const;
    static Color_d Shade( const std::vector< Light > & _lights, const Vector3 & _point, const Vector3 & _normal ); // light received by a surface
    Color_d At( const Vector & _position ) const; // light received by a speck of dust

    // for the shaders: ( x, y, radius, height ) and ( r, g, b, 0 )
    std::vector< ShaderProgram::Float4 > Positions() const;
    std::vector< ShaderProgram::Float4 > Colors() const;
    static double Falloff( const double _distanceSquared, const double _radius );
    int Count() const { return static_cast< int >( m_lights.size() ); }

private:
    Vector m_screen;
    std::vector< Light > m_lights;
    std::vector< Occluder > m_occluders;
};

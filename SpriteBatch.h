#pragma once

#include "Gpu.h"


// --------------
// Thousands of small soft shapes in one draw call (stars, sparks, beams, smoke, debris): NanoVG tessellates every shape on the CPU,
// here each one is an instanced quad shaped by a shader. Logical coordinates, drawn in the order they are added.
class SpriteBatch
{
public:
    enum class eShape : int
    {
        glow,  // a soft disc
        beam,  // a streak along its x axis, with a white-hot core
        smoke, // a ragged puff
        shard, // a sharp splinter
        flare, // a star with a long horizontal streak, as in a lens
        boulder, // a rock passing right in front of the lens: out of focus, its edge catching the sun
    };
    struct Sprite
    {
        eShape shape{ eShape::glow };
        Vector position;
        Vector half;         // half extents, along and across its axis
        double angle{ 0 };
        Color_d color;       // alpha 0: pure light, added; 1: covers what is behind (the color is multiplied by it)
        double seed{ 0 };
    };

    SpriteBatch();
    ~SpriteBatch();
    SpriteBatch( const SpriteBatch & ) = delete;
    SpriteBatch & operator = ( const SpriteBatch & ) = delete;

public:
    void Add( const Sprite & _sprite );
    void Light( const eShape _shape, const Vector & _position, const Vector & _half, const double _angle, const Color_d & _color, const double _intensity ); // added light
    void Flush( const Vector & _screen ); // draws everything into the current target; empties the batch

private:
    struct Instance
    {
        float x, y, halfX, halfY;
        float cos, sin, shape, seed;
        float r, g, b, a;
    };

private:
    const ShaderProgram m_program;
    unsigned int m_vertexArray{ 0 }, m_buffer{ 0 };
    std::vector< Instance > m_instances; // reused each frame
};

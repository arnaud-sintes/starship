#pragma once

#include "core/Maths.h"


// --------------
// Thin RAII wrappers over the OpenGL objects shared by the rendering passes (Backdrop, SpriteBatch, EnergyShield, PostProcess).
// They must be created, used and destroyed while the OpenGL context is current. Errors are thrown (std::runtime_error).
class ShaderProgram
{
public:
    ShaderProgram( const std::string & _name, const std::string & _vertex, const std::string & _fragment ); // without the #version line
    ~ShaderProgram();
    ShaderProgram( const ShaderProgram & ) = delete;
    ShaderProgram & operator = ( const ShaderProgram & ) = delete;

public:
    using Float4 = std::array< float, 4 >;

    void Use() const; // the setters below apply to the program in use
    void Set( const char * _uniform, const int _value ) const;
    void Set( const char * _uniform, const double _value ) const;
    void Set( const char * _uniform, const Vector & _value ) const;  // vec2
    void Set( const char * _uniform, const Color_d & _value ) const; // vec4
    void Set( const char * _uniform, const std::vector< Float4 > & _values ) const; // vec4[]
    void SetTexture( const char * _uniform, const int _unit, const unsigned int _texture ) const;

private:
    int _Location( const char * _uniform ) const;

private:
    unsigned int m_program{ 0 };
    mutable std::unordered_map< std::string, int > m_locations;
};


// --------------
// A floating-point color texture to draw into: colors may go far above 1, that is what the bloom and the tone mapping feed on
class RenderTarget
{
public:
    RenderTarget( const Dimension_ui & _dimension, const bool _stencil = false ); // NanoVG needs the stencil
    ~RenderTarget();
    RenderTarget( const RenderTarget & ) = delete;
    RenderTarget & operator = ( const RenderTarget & ) = delete;

public:
    void Bind() const; // becomes the destination of the drawing, viewport included
    void Clear() const; // to black, bound
    unsigned int Texture() const { return m_texture; }
    const Dimension_ui & Dimension() const { return m_dimension; }

private:
    const Dimension_ui m_dimension;
    unsigned int m_frameBuffer{ 0 }, m_texture{ 0 }, m_renderBuffer{ 0 };
};


// --------------
// What the GPU really spent on a frame (the queries are read back a few frames later, so that nothing waits)
class GpuTimer
{
public:
    GpuTimer();
    ~GpuTimer();
    GpuTimer( const GpuTimer & ) = delete;
    GpuTimer & operator = ( const GpuTimer & ) = delete;

public:
    void Begin();
    void End();
    double Milliseconds() const { return m_milliseconds; } // smoothed

private:
    static constexpr size_t m_count{ 4 };
    std::array< unsigned int, m_count > m_queries{};
    std::array< bool, m_count > m_pending{};
    size_t m_index{ 0 };
    bool m_running{ false };
    double m_milliseconds{ 0 };
};


// --------------
struct Gpu
{
    enum class eBlend
    {
        none,
        add,           // light over light
        premultiplied, // color + destination * ( 1 - alpha ): alpha 0 adds, alpha 1 covers
    };

    static void SetState( const eBlend _blend ); // no culling, no depth, no stencil: a clean state after NanoVG
    static void BindBackBuffer( const Dimension_ui & _dimension );
    static void DrawFullScreen(); // a triangle covering the target, to be used with vertexFullScreen
    static void DrawQuad( const int _instances = 1 ); // gl_VertexID 0..3, a triangle strip

    static const char * const vertexFullScreen; // gives vUv
    static const char * const noise;            // GLSL: hash, value noise and fbm in 2D and 3D
};

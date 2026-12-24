#include "Gpu.h"

#include "external/glew/glew.h"

#include <stdexcept>


namespace
{
    constexpr const char * version{ "#version 330 core\n" };

    unsigned int Compile( const std::string & _name, const unsigned int _type, const std::string & _source )
    {
        const auto shader{ ::glCreateShader( _type ) };
        const std::string source{ version + _source };
        const char * text{ source.c_str() };
        ::glShaderSource( shader, 1, &text, nullptr );
        ::glCompileShader( shader );
        GLint status{ GL_FALSE };
        ::glGetShaderiv( shader, GL_COMPILE_STATUS, &status );
        if( status != GL_TRUE ) {
            std::array< char, 4096 > log{};
            ::glGetShaderInfoLog( shader, static_cast< GLsizei >( log.size() ), nullptr, log.data() );
            throw std::runtime_error{ std::format( "shader '{}' ({}): {}", _name, _type == GL_VERTEX_SHADER ? "vertex" : "fragment", log.data() ) };
        }
        return shader;
    }

    unsigned int EmptyVertexArray() // the core profile wants one bound, even when the vertices come from gl_VertexID
    {
        static const unsigned int vertexArray{ [] {
                unsigned int name{ 0 };
                ::glGenVertexArrays( 1, &name );
                return name;
            }() };
        return vertexArray;
    }
}


const char * const Gpu::vertexFullScreen{ R"(
    out vec2 vUv;
    void main() {
        vec2 p = vec2( ( gl_VertexID << 1 ) & 2, gl_VertexID & 2 );
        vUv = p;
        gl_Position = vec4( p * 2.0 - 1.0, 0.0, 1.0 );
    }
)" };


const char * const Gpu::noise{ R"(
    float hash12( vec2 p ) {
        vec3 q = fract( vec3( p.xyx ) * 0.1031 );
        q += dot( q, q.yzx + 33.33 );
        return fract( ( q.x + q.y ) * q.z );
    }
    float hash13( vec3 p ) {
        p = fract( p * 0.1031 );
        p += dot( p, p.zyx + 31.32 );
        return fract( ( p.x + p.y ) * p.z );
    }
    float noise2( vec2 p ) {
        vec2 i = floor( p ), f = fract( p );
        f = f * f * ( 3.0 - 2.0 * f );
        return mix( mix( hash12( i ), hash12( i + vec2( 1, 0 ) ), f.x ),
                    mix( hash12( i + vec2( 0, 1 ) ), hash12( i + vec2( 1, 1 ) ), f.x ), f.y );
    }
    float noise3( vec3 p ) {
        vec3 i = floor( p ), f = fract( p );
        f = f * f * ( 3.0 - 2.0 * f );
        return mix( mix( mix( hash13( i ), hash13( i + vec3( 1, 0, 0 ) ), f.x ),
                         mix( hash13( i + vec3( 0, 1, 0 ) ), hash13( i + vec3( 1, 1, 0 ) ), f.x ), f.y ),
                    mix( mix( hash13( i + vec3( 0, 0, 1 ) ), hash13( i + vec3( 1, 0, 1 ) ), f.x ),
                         mix( hash13( i + vec3( 0, 1, 1 ) ), hash13( i + vec3( 1, 1, 1 ) ), f.x ), f.y ), f.z );
    }
    float fbm2( vec2 p, int octaves ) {
        float sum = 0.0, amplitude = 0.5;
        for( int i = 0; i < octaves; i++ ) {
            sum += amplitude * noise2( p );
            p = mat2( 1.6, 1.2, -1.2, 1.6 ) * p + 11.7;
            amplitude *= 0.5;
        }
        return sum;
    }
    float fbm3( vec3 p, int octaves ) {
        float sum = 0.0, amplitude = 0.5;
        for( int i = 0; i < octaves; i++ ) {
            sum += amplitude * noise3( p );
            p = p.yzx * 2.03 + 7.1;
            amplitude *= 0.5;
        }
        return sum;
    }
)" };


void Gpu::SetState( const eBlend _blend )
{
    ::glDisable( GL_CULL_FACE );
    ::glDisable( GL_DEPTH_TEST );
    ::glDisable( GL_STENCIL_TEST );
    ::glDisable( GL_SCISSOR_TEST );
    ::glColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
    if( _blend == eBlend::none ) {
        ::glDisable( GL_BLEND );
        return;
    }
    ::glEnable( GL_BLEND );
    ::glBlendEquation( GL_FUNC_ADD );
    ::glBlendFunc( GL_ONE, _blend == eBlend::add ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA );
}


void Gpu::BindBackBuffer( const Dimension_ui & _dimension )
{
    ::glBindFramebuffer( GL_FRAMEBUFFER, 0 );
    ::glViewport( 0, 0, static_cast< GLsizei >( _dimension.width ), static_cast< GLsizei >( _dimension.height ) );
}


void Gpu::DrawFullScreen()
{
    ::glBindVertexArray( EmptyVertexArray() );
    ::glDrawArrays( GL_TRIANGLES, 0, 3 );
    ::glBindVertexArray( 0 );
}


void Gpu::DrawQuad( const int _instances )
{
    ::glBindVertexArray( EmptyVertexArray() );
    ::glDrawArraysInstanced( GL_TRIANGLE_STRIP, 0, 4, _instances );
    ::glBindVertexArray( 0 );
}


// --------------
ShaderProgram::ShaderProgram( const std::string & _name, const std::string & _vertex, const std::string & _fragment )
{
    const auto vertex{ Compile( _name, GL_VERTEX_SHADER, _vertex ) };
    const auto fragment{ Compile( _name, GL_FRAGMENT_SHADER, _fragment ) };
    m_program = ::glCreateProgram();
    ::glAttachShader( m_program, vertex );
    ::glAttachShader( m_program, fragment );
    ::glLinkProgram( m_program );
    ::glDeleteShader( vertex );
    ::glDeleteShader( fragment );
    GLint status{ GL_FALSE };
    ::glGetProgramiv( m_program, GL_LINK_STATUS, &status );
    if( status != GL_TRUE ) {
        std::array< char, 4096 > log{};
        ::glGetProgramInfoLog( m_program, static_cast< GLsizei >( log.size() ), nullptr, log.data() );
        throw std::runtime_error{ std::format( "shader '{}' (link): {}", _name, log.data() ) };
    }
}


ShaderProgram::~ShaderProgram()
{
    ::glDeleteProgram( m_program );
}


void ShaderProgram::Use() const
{
    ::glUseProgram( m_program );
}


int ShaderProgram::_Location( const char * _uniform ) const
{
    const auto found{ m_locations.find( _uniform ) };
    if( found != m_locations.end() )
        return found->second;
    return m_locations.emplace( _uniform, ::glGetUniformLocation( m_program, _uniform ) ).first->second;
}


void ShaderProgram::Set( const char * _uniform, const int _value ) const
{
    ::glUniform1i( _Location( _uniform ), _value );
}


void ShaderProgram::Set( const char * _uniform, const double _value ) const
{
    ::glUniform1f( _Location( _uniform ), static_cast< float >( _value ) );
}


void ShaderProgram::Set( const char * _uniform, const Vector & _value ) const
{
    const auto value{ _value.ToFloat() };
    ::glUniform2f( _Location( _uniform ), value.u, value.v );
}


void ShaderProgram::Set( const char * _uniform, const Color_d & _value ) const
{
    const auto value{ _value.ToType< float >() };
    ::glUniform4f( _Location( _uniform ), value.r, value.g, value.b, value.a );
}


void ShaderProgram::Set( const char * _uniform, const std::vector< Float4 > & _values ) const
{
    if( !_values.empty() )
        ::glUniform4fv( _Location( _uniform ), static_cast< GLsizei >( _values.size() ), _values.front().data() );
}


void ShaderProgram::SetTexture( const char * _uniform, const int _unit, const unsigned int _texture ) const
{
    ::glActiveTexture( GL_TEXTURE0 + static_cast< GLenum >( _unit ) );
    ::glBindTexture( GL_TEXTURE_2D, _texture );
    ::glActiveTexture( GL_TEXTURE0 );
    ::glUniform1i( _Location( _uniform ), _unit );
}


// --------------
RenderTarget::RenderTarget( const Dimension_ui & _dimension, const bool _stencil )
    : m_dimension{ std::max( _dimension.width, 1u ), std::max( _dimension.height, 1u ) }
{
    const auto width{ static_cast< GLsizei >( m_dimension.width ) }, height{ static_cast< GLsizei >( m_dimension.height ) };
    ::glGenTextures( 1, &m_texture );
    ::glBindTexture( GL_TEXTURE_2D, m_texture );
    ::glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr );
    ::glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
    ::glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
    // mirrored: a shaken or bent picture never shows a border
    ::glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT );
    ::glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT );
    ::glBindTexture( GL_TEXTURE_2D, 0 );
    ::glGenFramebuffers( 1, &m_frameBuffer );
    ::glBindFramebuffer( GL_FRAMEBUFFER, m_frameBuffer );
    ::glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_texture, 0 );
    if( _stencil ) {
        ::glGenRenderbuffers( 1, &m_renderBuffer );
        ::glBindRenderbuffer( GL_RENDERBUFFER, m_renderBuffer );
        ::glRenderbufferStorage( GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height );
        ::glBindRenderbuffer( GL_RENDERBUFFER, 0 );
        ::glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_renderBuffer );
    }
    const auto status{ ::glCheckFramebufferStatus( GL_FRAMEBUFFER ) };
    ::glBindFramebuffer( GL_FRAMEBUFFER, 0 );
    if( status != GL_FRAMEBUFFER_COMPLETE )
        throw std::runtime_error{ std::format( "render target {}x{}: incomplete (0x{:x})", m_dimension.width, m_dimension.height, status ) };
}


RenderTarget::~RenderTarget()
{
    ::glDeleteFramebuffers( 1, &m_frameBuffer );
    ::glDeleteTextures( 1, &m_texture );
    if( m_renderBuffer != 0 )
        ::glDeleteRenderbuffers( 1, &m_renderBuffer );
}


void RenderTarget::Bind() const
{
    ::glBindFramebuffer( GL_FRAMEBUFFER, m_frameBuffer );
    ::glViewport( 0, 0, static_cast< GLsizei >( m_dimension.width ), static_cast< GLsizei >( m_dimension.height ) );
}


void RenderTarget::Clear() const
{
    ::glColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
    ::glStencilMask( 0xffffffff );
    ::glClearColor( 0, 0, 0, 1 );
    ::glClear( GL_COLOR_BUFFER_BIT | ( m_renderBuffer != 0 ? GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT : 0 ) );
}


// --------------
GpuTimer::GpuTimer()
{
    ::glGenQueries( static_cast< GLsizei >( m_count ), m_queries.data() );
}


GpuTimer::~GpuTimer()
{
    ::glDeleteQueries( static_cast< GLsizei >( m_count ), m_queries.data() );
}


void GpuTimer::Begin()
{
    auto & pending{ m_pending.at( m_index ) };
    if( pending ) { // the oldest query: its result is there, unless the GPU is far behind (then this frame is not measured)
        GLint available{ GL_FALSE };
        ::glGetQueryObjectiv( m_queries.at( m_index ), GL_QUERY_RESULT_AVAILABLE, &available );
        if( available == GL_FALSE )
            return;
        GLuint64 nanoseconds{ 0 };
        ::glGetQueryObjectui64v( m_queries.at( m_index ), GL_QUERY_RESULT, &nanoseconds );
        const auto milliseconds{ static_cast< double >( nanoseconds ) * 1e-6 };
        m_milliseconds += ( milliseconds - m_milliseconds ) * ( m_milliseconds == 0 ? 1.0 : 0.05 );
        pending = false;
    }
    ::glBeginQuery( GL_TIME_ELAPSED, m_queries.at( m_index ) );
    m_running = true;
}


void GpuTimer::End()
{
    if( !m_running )
        return;
    ::glEndQuery( GL_TIME_ELAPSED );
    m_running = false;
    m_pending.at( m_index ) = true;
    m_index = ( m_index + 1 ) % m_count;
}

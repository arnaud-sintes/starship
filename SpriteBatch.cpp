#include "SpriteBatch.h"

#include "external/glew/glew.h"


namespace
{
    constexpr const char * vertex{ R"(
        layout( location = 0 ) in vec4 aPlace; // position, half extents
        layout( location = 1 ) in vec4 aStyle; // cos, sin, shape, seed
        layout( location = 2 ) in vec4 aColor;
        uniform vec2 uScreen;
        out vec2 vLocal;
        flat out int vShape;
        flat out float vSeed;
        flat out vec4 vColor;
        void main() {
            vec2 corner = vec2( gl_VertexID & 1, gl_VertexID >> 1 ) * 2.0 - 1.0;
            vec2 offset = corner * aPlace.zw;
            vec2 place = aPlace.xy + vec2( offset.x * aStyle.x - offset.y * aStyle.y, offset.x * aStyle.y + offset.y * aStyle.x );
            vLocal = corner;
            vShape = int( aStyle.z + 0.5 );
            vSeed = aStyle.w;
            vColor = aColor;
            gl_Position = vec4( ( place / uScreen * 2.0 - 1.0 ) * vec2( 1.0, -1.0 ), 0.0, 1.0 );
        }
    )" };

    constexpr const char * fragment{ R"(
        in vec2 vLocal;
        flat in int vShape;
        flat in float vSeed;
        flat in vec4 vColor;
        out vec4 oColor;
        void main() {
            float r2 = dot( vLocal, vLocal );
            float shape = 0.0, core = 0.0;
            if( vShape == 0 )
                shape = exp( -r2 * 4.5 ) * smoothstep( 1.0, 0.7, r2 );
            else if( vShape == 1 ) {
                float ends = smoothstep( 1.0, 0.55, abs( vLocal.x ) );
                float y2 = vLocal.y * vLocal.y;
                shape = exp( -y2 * 9.0 ) * smoothstep( 1.0, 0.6, y2 ) * ends;
                core = exp( -y2 * 60.0 ) * ends;
            }
            else if( vShape == 2 ) {
                if( r2 >= 1.0 )
                    discard;
                float ragged = fbm2( vLocal * 1.7 + vSeed * 61.0, 4 );
                shape = ( 1.0 - r2 ) * smoothstep( 0.22, 0.7, ragged + ( 1.0 - r2 ) * 0.28 );
            }
            else if( vShape == 3 ) {
                // a triangle, a different one for every seed
                vec2 a = vec2( 0.95, 0.5 * sin( vSeed * 40.0 ) ), b = vec2( -0.8, 0.8 ), c = vec2( -0.5 - 0.4 * fract( vSeed * 7.0 ), -0.85 );
                vec3 e = vec3( ( b.x - a.x ) * ( vLocal.y - a.y ) - ( b.y - a.y ) * ( vLocal.x - a.x ),
                               ( c.x - b.x ) * ( vLocal.y - b.y ) - ( c.y - b.y ) * ( vLocal.x - b.x ),
                               ( a.x - c.x ) * ( vLocal.y - c.y ) - ( a.y - c.y ) * ( vLocal.x - c.x ) );
                float side = min( min( e.x, e.y ), e.z ), other = max( max( e.x, e.y ), e.z );
                float inside = max( side, -other );
                shape = smoothstep( 0.0, fwidth( inside ) * 1.5 + 1e-4, inside );
            }
            else if( vShape == 5 ) {
                float ragged = fbm2( normalize( vLocal + 1e-4 ) * 1.3 + vSeed * 47.0, 3 );
                float r = sqrt( r2 ) * ( 0.85 + 0.75 * ragged );
                shape = smoothstep( 1.0, 0.62, r );
                float side = dot( vLocal, vec2( -0.82, -0.57 ) );
                core = shape * smoothstep( 0.25, 0.9, side ) * smoothstep( 0.35, 0.8, r ) * 2.2;
            }
            else {
                vec2 q = abs( vLocal );
                float edge = smoothstep( 1.0, 0.6, max( q.x, q.y ) );
                float streak = exp( -q.y * 42.0 ) * exp( -q.x * 3.2 ) + 0.45 * exp( -q.x * 60.0 ) * exp( -q.y * 7.0 );
                shape = ( streak * 0.8 + exp( -r2 * 34.0 ) ) * edge;
                core = exp( -r2 * 160.0 ) * edge;
            }
            float peak = max( max( vColor.r, vColor.g ), vColor.b );
            // opaque shapes take their color premultiplied; pure light (alpha 0) is just added
            vec3 color = vColor.rgb * ( vColor.a > 0.0 ? vColor.a : 1.0 ) * ( shape + core ) + vec3( peak * core * 0.7 );
            oColor = vec4( color, vColor.a * shape );
        }
    )" };
}


SpriteBatch::SpriteBatch()
    : m_program{ "sprites", vertex, std::string{ Gpu::noise } + fragment }
{
    ::glGenVertexArrays( 1, &m_vertexArray );
    ::glGenBuffers( 1, &m_buffer );
    ::glBindVertexArray( m_vertexArray );
    ::glBindBuffer( GL_ARRAY_BUFFER, m_buffer );
    for( GLuint i{ 0 }; i < 3; i++ ) {
        ::glEnableVertexAttribArray( i );
        ::glVertexAttribPointer( i, 4, GL_FLOAT, GL_FALSE, sizeof( Instance ), reinterpret_cast< const void * >( static_cast< size_t >( i ) * 4 * sizeof( float ) ) );
        ::glVertexAttribDivisor( i, 1 );
    }
    ::glBindVertexArray( 0 );
    ::glBindBuffer( GL_ARRAY_BUFFER, 0 );
}


SpriteBatch::~SpriteBatch()
{
    ::glDeleteBuffers( 1, &m_buffer );
    ::glDeleteVertexArrays( 1, &m_vertexArray );
}


void SpriteBatch::Add( const Sprite & _sprite )
{
    const auto position{ _sprite.position.ToFloat() };
    const auto half{ _sprite.half.ToFloat() };
    const auto color{ _sprite.color.ToType< float >() };
    m_instances.emplace_back( Instance{ position.u, position.v, half.u, half.v,
        static_cast< float >( std::cos( _sprite.angle ) ), static_cast< float >( std::sin( _sprite.angle ) ), static_cast< float >( _sprite.shape ), static_cast< float >( _sprite.seed ),
        color.r, color.g, color.b, color.a } );
}


void SpriteBatch::Light( const eShape _shape, const Vector & _position, const Vector & _half, const double _angle, const Color_d & _color, const double _intensity )
{
    if( _intensity > 0 )
        Add( { _shape, _position, _half, _angle, { _color.r * _intensity, _color.g * _intensity, _color.b * _intensity, 0 } } );
}


void SpriteBatch::Flush( const Vector & _screen )
{
    if( m_instances.empty() )
        return;
    Gpu::SetState( Gpu::eBlend::premultiplied );
    m_program.Use();
    m_program.Set( "uScreen", _screen );
    ::glBindVertexArray( m_vertexArray );
    ::glBindBuffer( GL_ARRAY_BUFFER, m_buffer );
    ::glBufferData( GL_ARRAY_BUFFER, static_cast< GLsizeiptr >( m_instances.size() * sizeof( Instance ) ), m_instances.data(), GL_STREAM_DRAW );
    ::glDrawArraysInstanced( GL_TRIANGLE_STRIP, 0, 4, static_cast< GLsizei >( m_instances.size() ) );
    ::glBindBuffer( GL_ARRAY_BUFFER, 0 );
    ::glBindVertexArray( 0 );
    ::glUseProgram( 0 );
    m_instances.clear();
}

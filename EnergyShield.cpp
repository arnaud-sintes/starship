#include "EnergyShield.h"


namespace
{
    constexpr const char * vertex{ R"(
        uniform vec2 uScreen;
        uniform vec4 uBubble; // position, radius
        out vec2 vLocal;
        void main() {
            vLocal = ( vec2( gl_VertexID & 1, gl_VertexID >> 1 ) * 2.0 - 1.0 ) * 1.35;
            gl_Position = vec4( ( ( uBubble.xy + vLocal * uBubble.z ) / uScreen * 2.0 - 1.0 ) * vec2( 1.0, -1.0 ), 0.0, 1.0 );
        }
    )" };

    constexpr const char * fragment{ R"(
        in vec2 vLocal;
        out vec4 oColor;
        uniform float uPulse, uPresence, uSeconds;
        uniform int uRipples;
        uniform vec4 uRipple[ 8 ]; // direction, age

        float cells( vec2 p ) { // the distance to the closest border of a hexagonal tiling, 0 on it
            const vec2 s = vec2( 1.0, 1.7320508 );
            vec4 centers = floor( vec4( p, p - vec2( 0.5, 1.0 ) ) / s.xyxy ) + 0.5;
            vec4 h = vec4( p - centers.xy * s, p - ( centers.zw + 0.5 ) * s );
            vec2 q = abs( dot( h.xy, h.xy ) < dot( h.zw, h.zw ) ? h.xy : h.zw );
            return 0.5 - max( dot( q, s * 0.5 ), q.x );
        }

        void main() {
            float r = length( vLocal );
            const vec3 plasma = vec3( 0.22, 1.0, 0.62 );
            vec3 color = vec3( 0.0 );
            float ripple = 0.0;
            for( int i = 0; i < uRipples; i++ ) {
                float d = length( vLocal - uRipple[ i ].xy ), age = uRipple[ i ].z;
                float wave = ( d - age * 1.9 ) * 9.0;
                ripple += exp( -wave * wave ) * ( 1.0 - age ) + exp( -d * d * 30.0 ) * ( 1.0 - age ) * ( 1.0 - age );
            }
            ripple = ripple / ( 1.0 + 0.7 * ripple ) * ( 0.25 + 0.75 * smoothstep( 0.1, 0.7, r ) ); // the ship must stay visible under fire
            float pulse = ( r - uPulse ) * 16.0;
            pulse = exp( -pulse * pulse );
            if( r < 1.0 ) {
                float z = sqrt( 1.0 - r * r );
                float border = cells( vLocal / ( 0.4 + 0.6 * z ) * 4.6 + vec2( uSeconds * 0.12, 0.0 ) );
                float lattice = smoothstep( 0.07, 0.0, border );
                float skin = pow( 1.0 - z, 2.4 );
                float shimmer = 0.75 + 0.25 * sin( uSeconds * 3.0 + vLocal.y * 9.0 );
                color = plasma * ( skin * 0.75 + lattice * ( 0.05 + 0.28 * skin ) * shimmer + pulse * ( 0.32 + 0.45 * lattice ) );
                color += mix( plasma, vec3( 1.0 ), 0.55 ) * ripple * ( 0.40 + 2.2 * lattice );
            }
            color += plasma * exp( -abs( r - 1.0 ) * 34.0 ) * ( 0.45 + ripple * 1.2 ); // its outline, and a glow around
            color += plasma * exp( -max( r - 1.0, 0.0 ) * 8.0 ) * step( 1.0, r ) * 0.10 * smoothstep( 1.35, 1.1, r );
            oColor = vec4( color * uPresence, 0.0 );
        }
    )" };
}


EnergyShield::EnergyShield()
    : m_program{ "energy shield", vertex, fragment }
{}


void EnergyShield::Draw( const Vector & _screen, const Vector & _center, const double _radius, const double _pulse, const double _presence, const double _seconds, const std::vector< Ripple > & _ripples ) const
{
    std::vector< ShaderProgram::Float4 > ripples;
    for( const auto & ripple : _ripples ) {
        if( ripples.size() == maxRipples )
            break;
        const auto place{ Vector::From( ripple.angle, 0.92 ).ToFloat() };
        ripples.emplace_back( ShaderProgram::Float4{ place.u, place.v, static_cast< float >( ripple.age ), 0.0f } );
    }
    Gpu::SetState( Gpu::eBlend::premultiplied );
    m_program.Use();
    m_program.Set( "uScreen", _screen );
    m_program.Set( "uBubble", Color_d{ _center.u, _center.v, _radius, 0 } );
    m_program.Set( "uPulse", _pulse );
    m_program.Set( "uPresence", _presence );
    m_program.Set( "uSeconds", _seconds );
    m_program.Set( "uRipples", static_cast< int >( ripples.size() ) );
    m_program.Set( "uRipple", ripples );
    Gpu::DrawQuad();
}

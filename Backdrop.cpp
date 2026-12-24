#include "Backdrop.h"


namespace
{
    constexpr const char * gas{ R"(
        in vec2 vUv;
        out vec4 oColor;
        uniform vec2 uScreen, uTravel;
        uniform float uSeconds, uGlare, uShafts, uCloseness;
        uniform vec4 uLandmark; // position, radius, presence
        uniform vec4 uStretch; // direction, how much
        uniform int uOctaves;
        uniform vec4 uGasDeep, uGasBody, uGasVeil, uSun;
        uniform int uLights, uWells, uShadows;
        uniform vec4 uLightAt[ 32 ], uLightColor[ 32 ];
        uniform vec4 uWell[ 40 ]; // position, radius, pull

        // how much of the light at l reaches p past a planet: a soft shadow, sharper near the planet
        float shadow( vec2 p, vec2 l, vec3 planet ) {
            vec2 path = l - p;
            float along = clamp( dot( planet.xy - p, path ) / max( dot( path, path ), 1.0 ), 0.0, 1.0 );
            float distance = length( p + path * along - planet.xy ) / planet.z;
            float blur = 0.12 + 0.5 * ( 1.0 - along ) * smoothstep( 0.0, 900.0, length( path ) );
            return smoothstep( 1.0 - blur, 1.0 + blur, distance );
        }

        // Stellis Secura and its belt of attractors: seas, dry continents, clouds, and the mines of the guild shining in its night.
        // d: from its center, in radii; edge: size of a pixel. Returns its light and how much it covers
        vec4 secura( vec2 d, float edge ) {
            float r = length( d );
            float cover = 1.0 - smoothstep( 1.0 - edge, 1.0 + edge, r );
            const vec3 key = normalize( vec3( -0.62, -0.42, 0.42 ) );
            const vec3 air = vec3( 0.16, 0.50, 0.95 );
            vec3 color = vec3( 0.0 );
            float dayside = smoothstep( -0.75, 0.7, dot( d / max( r, 0.001 ), normalize( key.xy ) ) );
            if( cover > 0.0 ) {
                vec3 n = vec3( d, sqrt( max( 1.0 - r * r, 0.0 ) ) );
                float turn = uSeconds * 0.006;
                vec3 g = vec3( 0.93 * n.x + 0.37 * n.y, 0.93 * n.y - 0.37 * n.x, n.z );
                g = vec3( g.x * cos( turn ) + g.z * sin( turn ), g.y, g.z * cos( turn ) - g.x * sin( turn ) );
                float detail = fbm3( g * 7.0 + 9.0, uOctaves );
                float land = fbm3( g * 1.9 + 4.0, uOctaves ) + ( detail - 0.5 ) * 0.16;
                float coast = smoothstep( 0.49, 0.53, land );
                float clouds = smoothstep( 0.50, 0.76, fbm3( g * vec3( 2.0, 5.2, 2.0 ) + 1.6 * land + uSeconds * 0.004, uOctaves ) );
                float sun = dot( n, key ) + ( detail - 0.5 ) * 0.12 * coast;
                float light = smoothstep( -0.12, 0.70, sun );
                color = mix( vec3( 0.015, 0.075, 0.14 ), mix( vec3( 0.17, 0.15, 0.09 ), vec3( 0.44, 0.30, 0.16 ), smoothstep( 0.35, 0.68, detail ) ), coast );
                float shine = max( dot( n, normalize( key + vec3( 0.0, 0.0, 1.0 ) ) ), 0.0 ); // of the sun on the sea, broken by the waves
                color += vec3( 0.50, 0.42, 0.30 ) * ( 0.75 * pow( shine, 420.0 ) + 0.16 * pow( shine, 70.0 ) ) * ( 0.35 + 1.3 * smoothstep( 0.36, 0.66, detail ) ) * ( 1.0 - coast );
                color = mix( color, vec3( 0.58, 0.63, 0.70 ), clouds * 0.8 ) * uSun.rgb * light * 1.1;
                float mines = smoothstep( 0.60, 0.74, fbm3( g * 23.0, 3 ) ) * coast * ( 1.0 - clouds );
                color += vec3( 1.0, 0.52, 0.16 ) * mines * smoothstep( 0.12, -0.22, sun );
                color += air * pow( 1.0 - n.z, 3.0 ) * ( 0.10 + 1.15 * light );
            }
            color = color * cover + air * exp( -max( r - 1.0, 0.0 ) * 13.0 ) * dayside * 0.5 * ( 1.0 - cover );
            // the belt, seen at an angle: its far half goes behind the planet
            vec2 q = vec2( 0.95 * d.x - 0.31 * d.y, 0.31 * d.x + 0.95 * d.y );
            q.y /= 0.23;
            float e = length( q );
            float band = smoothstep( 1.36, 1.50, e ) * smoothstep( 2.25, 1.85, e );
            if( band > 0.0 ) {
                float rings = fbm2( vec2( e * 15.0, 3.0 ), 4 );
                float dust = fbm2( vec2( e * 7.0, atan( q.y, q.x ) * 5.0 + uSeconds * 0.03 ), 4 );
                float visible = q.y > 0.0 ? 1.0 : 1.0 - cover;
                color += mix( vec3( 0.36, 0.26, 0.60 ), vec3( 0.18, 0.55, 0.66 ), rings ) * band * visible * smoothstep( 0.30, 0.75, rings ) * ( 0.35 + 1.1 * dust ) * ( 0.35 + 0.65 * dayside );
            }
            return vec4( color, cover );
        }

        void main() {
            vec2 p = vec2( vUv.x, 1.0 - vUv.y ) * uScreen;
            vec2 centered = ( p - uScreen * 0.5 ) / uCloseness;
            centered -= uStretch.xy * dot( centered, uStretch.xy ) * uStretch.z;

            // two sheets of gas at different depths, folded by a warp
            vec2 far = ( centered * 0.9 + uTravel * 0.10 ) * 0.0015;
            vec2 near = ( centered + uTravel * 0.32 ) * 0.0020 + 17.3;
            vec2 warp = vec2( fbm2( far * 1.3 + uSeconds * 0.006, uOctaves ), fbm2( far * 1.3 + vec2( 5.2, 1.3 ) - uSeconds * 0.005, uOctaves ) );
            float farGas = fbm2( far + 1.9 * warp, uOctaves );
            float nearGas = fbm2( near * 1.4 + 2.3 * warp.yx + uSeconds * 0.008, uOctaves );
            float body = smoothstep( 0.36, 0.74, farGas );
            float veil = smoothstep( 0.42, 0.78, nearGas );
            float filament = pow( clamp( 1.0 - abs( 2.0 * nearGas - 0.94 ) * 2.4, 0.0, 1.0 ), 3.0 );
            float lanes = 1.0 - 0.7 * smoothstep( 0.42, 0.72, fbm2( near * 0.9 + 1.4 * warp + 9.0, uOctaves ) );

            vec3 color = uGasDeep.rgb * ( 0.35 + 0.9 * farGas );
            color += uGasBody.rgb * body * ( 0.35 + 0.65 * farGas );
            color += uGasVeil.rgb * veil * body * 0.8;
            color += mix( uGasBody.rgb, uGasVeil.rgb, warp.x ) * filament * 0.45 * ( 0.3 + body );
            color *= lanes;

            vec2 fromPlanet = ( p - uLandmark.xy ) / max( uLandmark.z, 1.0 );
            if( uLandmark.w > 0.0 && dot( fromPlanet, fromPlanet ) < 5.5 ) {
                vec4 planet = secura( fromPlanet, uCloseness * 1.5 / uLandmark.z );
                color *= 1.0 - 0.75 * planet.a * uLandmark.w;
                color += planet.rgb * 0.62 * uLandmark.w * ( 1.0 - 0.5 * body * lanes ); // the gas drifts in front of it
            }

            // the glare of the sun, somewhere beyond the upper left corner, and its rays: seen where there is gas, cut by the planets
            vec2 sun = uScreen * vec2( -0.075, -0.18 ), away = ( p - sun ) / uCloseness;
            color += uSun.rgb * uGlare * exp( -length( away ) / 620.0 ) * ( 0.35 + farGas ) * lanes;
            float ray = atan( away.y, away.x );
            float beams = fbm2( vec2( ray * 9.0 + dot( uTravel, vec2( 0.00011, -0.00009 ) ), uSeconds * 0.035 ), 3 );
            beams = smoothstep( 0.44, 0.72, beams + 0.10 * ( nearGas - 0.5 ) ) * exp( -length( away ) / 1150.0 );
            for( int j = 0; j < uShadows && beams > 0.004; j++ )
                beams *= shadow( p, sun, uWell[ j ].xyz );
            color += uSun.rgb * uShafts * beams * ( 0.30 + 0.9 * farGas );

            // the gas falling around the strange attractors, in slow spirals: this is how far they pull
            float falling = 0.0;
            for( int i = 0; i < uWells; i++ ) {
                vec2 d = p - uWell[ i ].xy;
                float r = length( d ) / uWell[ i ].z;
                if( r > 7.0 )
                    continue;
                float reach = 1.0 - r / 7.0;
                float swirl = 0.7 + 0.3 * sin( atan( d.y, d.x ) * 3.0 + log( max( r, 0.4 ) ) * 6.0 + uSeconds * 0.9 + float( i ) * 2.0 );
                falling += reach * reach * swirl * ( 0.45 + 0.9 * nearGas ) * ( 0.45 + 0.75 * uWell[ i ].w );
            }
            color += vec3( 0.012, 0.15, 0.20 ) * ( falling / ( 1.0 + 0.35 * falling ) );

            // and the lights of the battle, scattered by the gas they cross
            vec3 lit = vec3( 0.0 );
            for( int i = 0; i < uLights; i++ ) {
                vec2 d = uLightAt[ i ].xy - p;
                float q = dot( d, d ) / ( uLightAt[ i ].z * uLightAt[ i ].z );
                if( q >= 1.0 )
                    continue;
                float falloff = ( 1.0 - q ) * ( 1.0 - q ) / ( 1.0 + 14.0 * q );
                for( int j = 0; j < uShadows; j++ ) {
                    vec2 toLight = uLightAt[ i ].xy - uWell[ j ].xy;
                    if( dot( toLight, toLight ) > uWell[ j ].z * uWell[ j ].z ) // not from the inside
                        falloff *= shadow( p, uLightAt[ i ].xy, uWell[ j ].xyz );
                }
                lit += uLightColor[ i ].rgb * falloff;
            }
            float dust = 0.10 + 0.55 * body * farGas + 0.5 * filament + 0.35 * veil;
            color += lit * dust * 0.42;
            oColor = vec4( color, 1.0 );
        }
    )" };

    constexpr const char * copy{ R"(
        in vec2 vUv;
        out vec4 oColor;
        uniform sampler2D uSource;
        void main() { oColor = vec4( texture( uSource, vUv ).rgb, 1.0 ); }
    )" };

    constexpr const char * planetVertex{ R"(
        uniform vec2 uScreen;
        uniform vec4 uPlanet; // position, radius, seed
        out vec2 vLocal;
        out vec2 vPlace;
        void main() {
            vLocal = ( vec2( gl_VertexID & 1, gl_VertexID >> 1 ) * 2.0 - 1.0 ) * 1.6;
            vPlace = uPlanet.xy + vLocal * uPlanet.z;
            gl_Position = vec4( ( vPlace / uScreen * 2.0 - 1.0 ) * vec2( 1.0, -1.0 ), 0.0, 1.0 );
        }
    )" };

    constexpr const char * planetSurface{ R"(
        in vec2 vLocal;
        in vec2 vPlace;
        out vec4 oColor;
        uniform vec4 uPlanet; // position, radius, seed
        uniform float uSeconds, uPull, uDamage;
        uniform int uOctaves;
        uniform vec4 uSun;
        uniform int uLights;
        uniform vec4 uLightAt[ 32 ], uLightColor[ 32 ];

        mat3 turn; // from the screen to the ground of the planet
        float seed;

        float relief( vec3 n ) {
            vec3 q = turn * n * ( 1.5 + 1.3 * fract( seed * 5.7 ) ) + seed * 31.0;
            if( fract( seed * 3.3 ) > 0.62 ) // a third of them are gaseous: bands instead of rocks
                q *= vec3( 0.5, 2.6, 0.5 );
            float fold = fbm3( q * 1.1, uOctaves );
            return fbm3( q + 1.6 * fold, uOctaves );
        }

        void main() {
            seed = uPlanet.w;
            float r = length( vLocal );
            float disc = 1.0 - smoothstep( 1.0 - fwidth( r ) * 1.5, 1.0, r );
            const vec3 key = normalize( vec3( -0.5, -0.35, 0.55 ) ); // the sun, from the upper left as for everything else
            vec3 air = mix( vec3( 0.14, 0.42, 1.0 ), vec3( 0.12, 0.75, 1.0 ), fract( seed * 7.3 ) );
            vec2 side = r > 0.0 ? vLocal / r : vec2( 0.0 );
            float dayside = 0.25 + 0.75 * smoothstep( -0.7, 0.8, dot( side, normalize( key.xy ) ) );
            vec3 color = vec3( 0.0 );
            if( r < 1.0 ) {
                vec3 n = vec3( vLocal, sqrt( 1.0 - r * r ) );
                float day = uSeconds * ( 0.03 + 0.03 * fract( seed * 9.1 ) ), lean = seed * 6.28;
                turn = mat3( cos( day ), 0, -sin( day ), 0, 1, 0, sin( day ), 0, cos( day ) )
                     * mat3( cos( lean ), sin( lean ), 0, -sin( lean ), cos( lean ), 0, 0, 0, 1 );

                // the ground, its relief tilting the light
                float h = relief( n );
                vec3 t = normalize( cross( n, vec3( 0.0, 1.0, 0.01 ) ) ), b = cross( n, t );
                float hx = relief( normalize( n + t * 0.03 ) ), hy = relief( normalize( n + b * 0.03 ) );
                vec3 ground = normalize( n - ( t * ( hx - h ) + b * ( hy - h ) ) * 9.0 );
                vec3 tint = 0.5 + 0.5 * cos( 6.28 * ( fract( seed * 13.7 ) * 0.55 + vec3( 0.52, 0.62, 0.72 ) ) );
                vec3 albedo = mix( vec3( 0.045, 0.05, 0.075 ), mix( vec3( 0.26, 0.28, 0.34 ), tint * 0.42, 0.6 ), smoothstep( 0.28, 0.72, h ) );

                color = albedo * ( 0.16 + uSun.rgb * 1.25 * max( dot( ground, key ), 0.0 ) * smoothstep( -0.15, 0.35, dot( n, key ) ) );
                for( int i = 0; i < uLights; i++ ) {
                    vec3 path = vec3( uLightAt[ i ].xy - vPlace, uPlanet.z * 0.55 + uLightAt[ i ].w - n.z * uPlanet.z * 0.6 );
                    float q = dot( path.xy, path.xy ) / ( uLightAt[ i ].z * uLightAt[ i ].z );
                    if( q >= 1.0 )
                        continue;
                    float falloff = ( 1.0 - q ) * ( 1.0 - q ) / ( 1.0 + 6.0 * q );
                    vec3 l = normalize( path );
                    float shine = pow( max( dot( ground, normalize( l + vec3( 0.0, 0.0, 1.0 ) ) ), 0.0 ), 22.0 );
                    color += uLightColor[ i ].rgb * falloff * ( albedo * 3.2 * max( dot( ground, l ), 0.0 ) + 0.16 * shine );
                }

                // the crust cracks open under fire, on something burning blue
                float vein = 1.0 - abs( 2.0 * fbm3( turn * n * 3.1 + seed * 17.0, min( uOctaves, 4 ) ) - 0.94 ) * 2.2;
                float blur = fwidth( vein ), sharp = 1.0 / ( 1.0 + 5.0 * blur ) * smoothstep( 0.05, 0.4, n.z ); // too thin to be drawn, near the limb: fades out instead of sparkling
                float crack = smoothstep( 0.95 - 0.30 * uDamage - blur, 1.0 + blur * 0.3, vein ) * smoothstep( 0.0, 0.12, uDamage ) * sharp;
                color += vec3( 0.25, 0.75, 1.0 ) * crack * ( 1.2 + 3.2 * uDamage ) * ( 0.8 + 0.2 * sin( uSeconds * 7.0 + h * 20.0 ) );
                // held by its pull: the energy surfaces
                color += air * smoothstep( 0.86 - blur, 1.0 + blur * 0.3, vein ) * uPull * 0.9 * sharp;

                float rim = pow( 1.0 - n.z, 2.6 );
                color += air * rim * ( 0.45 + 2.2 * uPull ) * dayside;
                color += air * smoothstep( 0.94, 0.995, r ) * ( 0.35 + 1.1 * uPull ); // a thin bright line: where it starts must be clear
            }
            float halo = exp( -max( r - 1.0, 0.0 ) * 9.0 ) * smoothstep( 1.6, 1.25, r ) * ( 0.16 + 0.85 * uPull ) * dayside;
            oColor = vec4( color * disc + air * halo * ( 1.0 - disc ), disc );
        }
    )" };

    ShaderProgram::Float4 Pack( const Vector & _position, const double _z, const double _w )
    {
        return { static_cast< float >( _position.u ), static_cast< float >( _position.v ), static_cast< float >( _z ), static_cast< float >( _w ) };
    }
}


Backdrop::Backdrop( const Dimension_ui & _physical, const bool _detailed )
    : m_detailed{ _detailed }
    , m_gas{ "gas", Gpu::vertexFullScreen, std::string{ Gpu::noise } + gas }
    , m_copy{ "copy", Gpu::vertexFullScreen, copy }
    , m_planet{ "planet", planetVertex, std::string{ Gpu::noise } + planetSurface }
    , m_gasTarget{ _physical >> ( _detailed ? 1u : 2u ) } // the gas is soft: half the resolution is plenty
{}


void Backdrop::PrepareGas( const Scene & _scene ) const
{
    // the wells, the closest to the middle of the screen first: they are the ones casting shadows
    std::vector< const Planet * > planets;
    for( const auto & planet : _scene.planets )
        planets.emplace_back( &planet );
    const auto center{ _scene.screen * 0.5 };
    std::ranges::sort( planets, [ & ]( const Planet * _a, const Planet * _b ) { return ( _a->position - center ).DistanceSquared() < ( _b->position - center ).DistanceSquared(); } );
    if( planets.size() > m_maxWells )
        planets.resize( m_maxWells );
    std::vector< ShaderProgram::Float4 > wells;
    for( const auto * planet : planets )
        wells.emplace_back( Pack( planet->position, planet->radius, planet->pull ) );

    m_gasTarget.Bind();
    Gpu::SetState( Gpu::eBlend::none );
    m_gas.Use();
    m_gas.Set( "uScreen", _scene.screen );
    m_gas.Set( "uTravel", _scene.travel );
    m_gas.Set( "uSeconds", _scene.seconds );
    m_gas.Set( "uCloseness", _scene.closeness );
    m_gas.Set( "uStretch", std::vector< ShaderProgram::Float4 >{ Pack( _scene.heading, 0.96 * _scene.stretch, 0 ) } );
    m_gas.Set( "uOctaves", m_detailed ? 5 : 3 );
    m_gas.Set( "uGasDeep", _scene.mood.gasDeep );
    m_gas.Set( "uGasBody", _scene.mood.gasBody );
    m_gas.Set( "uGasVeil", _scene.mood.gasVeil );
    m_gas.Set( "uSun", _scene.mood.sun );
    m_gas.Set( "uGlare", _scene.mood.glare );
    m_gas.Set( "uShafts", _scene.mood.shafts * ( 1 - _scene.stretch ) );
    m_gas.Set( "uLandmark", std::vector< ShaderProgram::Float4 >{ Pack( _scene.landmark.position, _scene.landmark.radius, _scene.landmark.radius > 0 ? _scene.landmark.presence : 0 ) } );
    m_gas.Set( "uLights", _scene.lights.Count() );
    m_gas.Set( "uLightAt", _scene.lights.Positions() );
    m_gas.Set( "uLightColor", _scene.lights.Colors() );
    m_gas.Set( "uWells", static_cast< int >( wells.size() ) );
    m_gas.Set( "uWell", wells );
    m_gas.Set( "uShadows", m_detailed ? static_cast< int >( std::min( wells.size(), m_maxShadows ) ) : 0 );
    Gpu::DrawFullScreen();
}


void Backdrop::DrawGas() const
{
    Gpu::SetState( Gpu::eBlend::none );
    m_copy.Use();
    m_copy.SetTexture( "uSource", 0, m_gasTarget.Texture() );
    Gpu::DrawFullScreen();
}


void Backdrop::DrawPlanets( const Scene & _scene ) const
{
    if( _scene.planets.empty() )
        return;
    Gpu::SetState( Gpu::eBlend::premultiplied );
    m_planet.Use();
    m_planet.Set( "uScreen", _scene.screen );
    m_planet.Set( "uSeconds", _scene.seconds );
    m_planet.Set( "uOctaves", m_detailed ? 5 : 3 );
    m_planet.Set( "uSun", _scene.mood.sun );
    m_planet.Set( "uLights", _scene.lights.Count() );
    m_planet.Set( "uLightAt", _scene.lights.Positions() );
    m_planet.Set( "uLightColor", _scene.lights.Colors() );
    for( const auto & planet : _scene.planets ) {
        const auto reach{ planet.radius * 1.6 };
        if( planet.position.u < -reach || planet.position.v < -reach || planet.position.u > _scene.screen.u + reach || planet.position.v > _scene.screen.v + reach )
            continue; // only its pull is on the screen
        m_planet.Set( "uPlanet", std::vector< ShaderProgram::Float4 >{ Pack( planet.position, planet.radius, planet.seed ) } );
        m_planet.Set( "uPull", planet.pull );
        m_planet.Set( "uDamage", planet.damage );
        Gpu::DrawQuad();
    }
}

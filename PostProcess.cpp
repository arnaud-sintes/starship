#include "PostProcess.h"


namespace
{
    // the scene holds display-like values that go beyond 1; squared, they are close enough to real light to be blurred and exposed

    constexpr const char * lens{ R"(
        in vec2 vUv;
        out vec4 oColor;
        uniform sampler2D uSource;
        uniform vec2 uScreen;
        uniform vec4 uLens; // position, radius of the ring
        void main() {
            vec2 uv = vUv;
            float shade = 1.0;
            if( uLens.z > 0.0 ) {
                vec2 p = vec2( vUv.x, 1.0 - vUv.y ) * uScreen, d = p - uLens.xy;
                float r = max( length( d ), 1.0 ), ring = uLens.z;
                float fade = smoothstep( ring * 9.0, ring * 2.0, r ); // the bend dies out far from the hole
                float turn = 0.9 * exp( -r / ( ring * 1.4 ) );         // and space is dragged along
                d = mat2( cos( turn ), sin( turn ), -sin( turn ), cos( turn ) ) * d;
                p = uLens.xy + d * ( 1.0 - fade * ring * ring / ( r * r ) );
                uv = vec2( p.x / uScreen.x, 1.0 - p.y / uScreen.y );
                shade = 1.0 + 1.6 * fade * exp( -pow( ( r - ring * 1.15 ) / ( ring * 0.22 ), 2.0 ) ); // the light piling up on the ring
            }
            oColor = vec4( texture( uSource, uv ).rgb * shade, 1.0 );
        }
    )" };

    constexpr const char * shrink{ R"(
        in vec2 vUv;
        out vec4 oColor;
        uniform sampler2D uSource;
        uniform vec2 uTexel;
        uniform float uFirst;
        vec3 tap( float x, float y ) {
            vec3 c = max( texture( uSource, vUv + vec2( x, y ) * uTexel ).rgb, 0.0 );
            if( uFirst > 0.5 ) { // only what is bright glows
                c = min( c * c, 40.0 );
                float peak = max( max( c.r, c.g ), c.b );
                c *= max( peak - 0.62, 0.0 ) / max( peak, 1e-4 );
            }
            return c;
        }
        void main() {
            vec3 c = tap( 0.0, 0.0 ) * 0.125;
            c += ( tap( -2.0, -2.0 ) + tap( 2.0, -2.0 ) + tap( -2.0, 2.0 ) + tap( 2.0, 2.0 ) ) * 0.03125;
            c += ( tap( 0.0, -2.0 ) + tap( -2.0, 0.0 ) + tap( 2.0, 0.0 ) + tap( 0.0, 2.0 ) ) * 0.0625;
            c += ( tap( -1.0, -1.0 ) + tap( 1.0, -1.0 ) + tap( -1.0, 1.0 ) + tap( 1.0, 1.0 ) ) * 0.125;
            oColor = vec4( c, 1.0 );
        }
    )" };

    constexpr const char * spread{ R"(
        in vec2 vUv;
        out vec4 oColor;
        uniform sampler2D uSource;
        uniform vec2 uTexel;
        uniform float uStrength;
        vec3 tap( float x, float y ) { return texture( uSource, vUv + vec2( x, y ) * uTexel ).rgb; }
        void main() {
            vec3 c = tap( 0.0, 0.0 ) * 4.0;
            c += ( tap( -1.0, 0.0 ) + tap( 1.0, 0.0 ) + tap( 0.0, -1.0 ) + tap( 0.0, 1.0 ) ) * 2.0;
            c += tap( -1.0, -1.0 ) + tap( 1.0, -1.0 ) + tap( -1.0, 1.0 ) + tap( 1.0, 1.0 );
            oColor = vec4( c / 16.0 * uStrength, 1.0 );
        }
    )" };

    constexpr const char * develop{ R"(
        in vec2 vUv;
        out vec4 oColor;
        uniform sampler2D uScene, uGlow;
        uniform vec2 uScreen, uShake;
        uniform float uSeconds, uZoom, uAberration, uExposure, uBloom, uVignette, uSaturation, uBars, uDanger;
        uniform vec4 uFlash, uShadows, uHighlights;
        uniform int uWaves, uHeats;
        uniform vec4 uWave[ 12 ]; // position, radius, width
        uniform vec4 uPush[ 12 ]; // strength
        uniform vec4 uHeat[ 8 ];  // position, angle, length
        uniform vec4 uBoil[ 8 ];  // strength

        void main() {
            // the camera
            vec2 centered = ( vUv - 0.5 ) / uZoom;
            vec2 p = ( vec2( centered.x, -centered.y ) + 0.5 ) * uScreen + uShake;

            // what bends the light
            vec2 bend = vec2( 0.0 );
            float split = 0.0;
            for( int i = 0; i < uWaves; i++ ) {
                vec2 d = p - uWave[ i ].xy;
                float r = max( length( d ), 1.0 ), x = ( r - uWave[ i ].z ) / uWave[ i ].w;
                if( abs( x ) < 1.0 ) {
                    float crest = ( 1.0 - x * x ) * ( 1.0 - x * x );
                    bend -= d / r * crest * uPush[ i ].x;
                    split += crest * uPush[ i ].x * 0.05;
                }
            }
            for( int i = 0; i < uHeats; i++ ) {
                vec2 d = p - uHeat[ i ].xy;
                vec2 axis = vec2( cos( uHeat[ i ].z ), sin( uHeat[ i ].z ) );
                float along = dot( d, axis ) / uHeat[ i ].w, across = dot( d, vec2( -axis.y, axis.x ) ) / ( uHeat[ i ].w * ( 0.16 + 0.26 * clamp( along, 0.0, 1.0 ) ) );
                float inside = smoothstep( 0.0, 0.15, along ) * smoothstep( 1.0, 0.3, along ) * smoothstep( 1.0, 0.2, abs( across ) );
                if( inside > 0.0 )
                    bend += ( vec2( noise2( p * 0.09 - axis * uSeconds * 34.0 ), noise2( p * 0.09 + 40.0 - axis * uSeconds * 34.0 ) ) - 0.5 ) * inside * uBoil[ i ].x;
            }
            vec2 q = p + bend;
            vec2 uv = vec2( q.x / uScreen.x, 1.0 - q.y / uScreen.y );

            // the colors split toward the borders, and on the crest of the shockwaves
            vec2 fringe = ( uv - 0.5 ) * ( uAberration * dot( uv - 0.5, uv - 0.5 ) * 4.0 + split * 0.004 );
            vec3 light;
            if( dot( abs( fringe ) * vec2( textureSize( uScene, 0 ) ), vec2( 1.0 ) ) < 0.4 ) { // less than what can be seen
                vec3 c = max( texture( uScene, uv ).rgb, 0.0 );
                light = c * c;
            }
            else { // from the red to the blue, as a glass would
                vec3 sum = vec3( 0.0 ), weight = vec3( 0.0 );
                for( int i = 0; i < 7; i++ ) {
                    float s = 1.0 - float( i ) / 3.0;
                    vec3 w = vec3( max( s + 0.34, 0.0 ), 1.0 - abs( s ) * 0.95, max( 0.34 - s, 0.0 ) );
                    vec3 c = max( texture( uScene, uv + fringe * s ).rgb, 0.0 );
                    sum += c * c * w;
                    weight += w;
                }
                light = sum / weight;
            }
            light += texture( uGlow, uv ).rgb * uBloom;

            // exposure, vignette, grade
            vec2 v = ( vUv - 0.5 ) * vec2( 1.0, 0.86 );
            float corner = smoothstep( 0.22, 0.80, length( v ) );
            light *= uExposure * ( 1.0 - uVignette * corner );
            light += vec3( 0.26, 0.01, 0.015 ) * uDanger * corner * corner;
            light *= uHighlights.rgb;
            light += uShadows.rgb * uShadows.rgb * ( 1.0 - smoothstep( 0.0, 0.12, dot( light, vec3( 0.33 ) ) ) );

            // the film: what is below 0.6 stays as drawn, the highlights roll off, the hottest ones burn to white
            float peak = max( max( light.r, light.g ), light.b );
            if( peak > 0.6 ) {
                float rolled = 0.6 + 0.4 * ( 1.0 - exp( -( peak - 0.6 ) / 0.55 ) );
                light = mix( light / peak, vec3( 1.0 ), 0.75 * smoothstep( 1.4, 14.0, peak ) ) * rolled;
            }
            vec3 color = sqrt( light );
            color = max( mix( vec3( dot( color, vec3( 0.30, 0.59, 0.11 ) ) ), color, uSaturation ), 0.0 );

            // a trace of grain, enough to erase the banding of the gradients
            float grain = hash12( gl_FragCoord.xy + fract( uSeconds * 7.13 ) * 611.0 ) - 0.5;
            color += grain * ( 0.012 + 0.012 * ( 1.0 - clamp( peak, 0.0, 1.0 ) ) );
            color = mix( color, uFlash.rgb, uFlash.a );
            float bar = 0.075 * uBars;
            color *= smoothstep( bar - 0.001, bar + 0.001, min( vUv.y, 1.0 - vUv.y ) + ( uBars > 0.0 ? 0.0 : 1.0 ) );
            oColor = vec4( color, 1.0 );
        }
    )" };

    Color_d Place( const Vector & _position, const double _z, const double _w )
    {
        return { _position.u, _position.v, _z, _w };
    }

    ShaderProgram::Float4 Pack( const Color_d & _values )
    {
        const auto values{ _values.ToType< float >() };
        return { values.r, values.g, values.b, values.a };
    }
}


PostProcess::PostProcess( const Dimension_ui & _physical, const bool _detailed )
    : m_lens{ "lens", Gpu::vertexFullScreen, lens }
    , m_shrink{ "bloom (shrink)", Gpu::vertexFullScreen, shrink }
    , m_spread{ "bloom (spread)", Gpu::vertexFullScreen, spread }
    , m_develop{ "develop", Gpu::vertexFullScreen, std::string{ Gpu::noise } + develop }
    , m_background{ _physical }
    , m_scene{ _physical, true }
{
    const unsigned int levels{ _detailed ? 7u : 5u };
    for( unsigned int level{ 1 }; level <= levels; level++ )
        m_blooms.emplace_back( std::make_unique< RenderTarget >( _physical >> level ) );
}


void PostProcess::BeginBackground() const
{
    m_background.Bind();
    m_background.Clear();
}


void PostProcess::BeginScene( const Vector & _screen, const Lens & _lens ) const
{
    m_scene.Bind();
    m_scene.Clear();
    Gpu::SetState( Gpu::eBlend::none );
    m_lens.Use();
    m_lens.SetTexture( "uSource", 0, m_background.Texture() );
    m_lens.Set( "uScreen", _screen );
    m_lens.Set( "uLens", Place( _lens.position, _lens.radius, 0 ) );
    Gpu::DrawFullScreen();
}


void PostProcess::Finish( const Look & _look, const Dimension_ui & _physical ) const
{
    // the bloom: the bright parts shrunk again and again, then spread back, each size adding its own halo
    const auto texel{ []( const RenderTarget & _target ) { return Vector{ 1.0 / _target.Dimension().width, 1.0 / _target.Dimension().height }; } };
    Gpu::SetState( Gpu::eBlend::none );
    m_shrink.Use();
    const RenderTarget * source{ &m_scene };
    for( const auto & bloom : m_blooms ) {
        bloom->Bind();
        m_shrink.SetTexture( "uSource", 0, source->Texture() );
        m_shrink.Set( "uTexel", texel( *source ) );
        m_shrink.Set( "uFirst", source == &m_scene ? 1.0 : 0.0 );
        Gpu::DrawFullScreen();
        source = bloom.get();
    }
    Gpu::SetState( Gpu::eBlend::add );
    m_spread.Use();
    for( auto level{ m_blooms.size() - 1 }; level > 0; level-- ) {
        m_blooms.at( level - 1 )->Bind();
        m_spread.SetTexture( "uSource", 0, m_blooms.at( level )->Texture() );
        m_spread.Set( "uTexel", texel( *m_blooms.at( level ) ) );
        m_spread.Set( "uStrength", 0.82 );
        Gpu::DrawFullScreen();
    }

    std::vector< ShaderProgram::Float4 > waves, pushes, heats, boils;
    for( const auto & wave : _look.shockwaves ) {
        if( waves.size() == maxShockwaves )
            break;
        waves.emplace_back( Pack( Place( wave.position, wave.radius, std::max( wave.width, 1.0 ) ) ) );
        pushes.emplace_back( Pack( { wave.strength, 0, 0, 0 } ) );
    }
    for( const auto & heat : _look.heats ) {
        if( heats.size() == maxHeats )
            break;
        heats.emplace_back( Pack( Place( heat.position, heat.angle, std::max( heat.length, 1.0 ) ) ) );
        boils.emplace_back( Pack( { heat.strength, 0, 0, 0 } ) );
    }

    Gpu::BindBackBuffer( _physical );
    Gpu::SetState( Gpu::eBlend::none );
    m_develop.Use();
    m_develop.SetTexture( "uScene", 0, m_scene.Texture() );
    m_develop.SetTexture( "uGlow", 1, m_blooms.front()->Texture() );
    m_develop.Set( "uScreen", _look.screen );
    m_develop.Set( "uShake", _look.shake );
    m_develop.Set( "uSeconds", std::fmod( _look.seconds, 1000.0 ) );
    m_develop.Set( "uZoom", _look.zoom );
    m_develop.Set( "uAberration", _look.aberration );
    m_develop.Set( "uExposure", _look.exposure );
    m_develop.Set( "uBloom", _look.bloom * 0.085 );
    m_develop.Set( "uVignette", _look.vignette );
    m_develop.Set( "uSaturation", _look.saturation );
    m_develop.Set( "uBars", _look.bars );
    m_develop.Set( "uDanger", _look.danger );
    m_develop.Set( "uFlash", _look.flash );
    m_develop.Set( "uShadows", _look.shadows );
    m_develop.Set( "uHighlights", _look.highlights );
    m_develop.Set( "uWaves", static_cast< int >( waves.size() ) );
    m_develop.Set( "uWave", waves );
    m_develop.Set( "uPush", pushes );
    m_develop.Set( "uHeats", static_cast< int >( heats.size() ) );
    m_develop.Set( "uHeat", heats );
    m_develop.Set( "uBoil", boils );
    Gpu::DrawFullScreen();
}

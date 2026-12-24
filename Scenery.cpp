#include "Scenery.h"


namespace
{
    constexpr Color_d none{ 0, 0, 0, 0 };
    constexpr int lastOfStage1{ 5 }, freePlay{ 12 };

    double Hash( const double _a, const double _b, const double _c = 0 ) // [ 0, 1 [
    {
        const auto v{ std::sin( _a * 127.1 + _b * 311.7 + _c * 74.7 ) * 43758.5453 };
        return v - std::floor( v );
    }

    Mesh3D Rock( const double _seed )
    {
        auto rock{ Mesh3D::Icosphere( 1, [ & ]( const int _index, const Vector3 &, Mesh3D::Face & _face ) {
                const auto shade{ 0.8 + 0.4 * Hash( _index, _seed ) };
                _face.color = { 0.30 * shade, 0.28 * shade, 0.29 * shade };
            } ) };
        const Vector3 stretch{ 1.15, 0.65 + 0.35 * Hash( _seed, 1 ), 0.60 + 0.3 * Hash( _seed, 2 ) };
        return rock.Transformed( [ & ]( const Vector3 & _point ) {
                const auto bumps{ 1 + 0.24 * std::sin( _point.x * 3.1 + _seed * 7 ) * std::sin( _point.y * 2.7 + _seed * 3 ) + 0.18 * std::sin( _point.z * 4.3 + _seed * 5 + _point.x * 2 ) };
                return Vector3{ _point.x * stretch.x, _point.y * stretch.y, _point.z * stretch.z } * bumps;
            } );
    }

    const Color_d steel{ 0.30, 0.31, 0.35 }, dark{ 0.13, 0.13, 0.16 }, rust{ 0.40, 0.24, 0.13 };

    Mesh3D Ribs() // the bare frame of a cargo hull
    {
        Mesh3D mesh{ Mesh3D::Beam( { -1, 0, -0.18 }, { 1, 0, -0.18 }, 0.05, steel, none ) };
        for( int i{ 0 }; i < 6; i++ ) {
            const auto x{ -0.85 + 0.33 * i }, reach{ 0.42 - 0.05 * std::abs( i - 2 ) };
            for( const auto side : { -1.0, 1.0 } ) {
                if( Hash( i, side ) < 0.2 ) // some are missing
                    continue;
                mesh.Append( Mesh3D::Beam( { x, 0, -0.18 }, { x, side * reach, 0.04 }, 0.035, rust, none ) );
                mesh.Append( Mesh3D::Beam( { x, side * reach, 0.04 }, { x, side * reach * 0.7, 0.38 }, 0.03, steel, none ) );
            }
        }
        mesh.Append( Mesh3D::Box( 0.45, 0.95, -0.40, 0.02, -0.12, 0.16, steel, dark, none ) ); // a piece of its hold
        return mesh;
    }

    Mesh3D Container()
    {
        auto mesh{ Mesh3D::Box( -0.9, 0.9, -0.38, 0.38, -0.36, 0.36, rust, dark, none ) };
        for( const auto x : { -0.60, -0.10, 0.40 } )
            mesh.Append( Mesh3D::Box( x, x + 0.12, -0.42, 0.42, -0.40, 0.40, steel, dark, none ) );
        return mesh;
    }

    Mesh3D BrokenRing() // of a station
    {
        Mesh3D mesh;
        constexpr int segments{ 14 };
        const auto place{ []( const int _i ) { const auto a{ Maths::Pi2 * _i / segments }; return Vector3{ std::cos( a ), std::sin( a ), 0 }; } };
        for( int i{ 0 }; i < 9; i++ )
            mesh.Append( Mesh3D::Beam( place( i ), place( i + 1 ), i % 3 == 0 ? 0.13 : 0.085, i % 3 == 0 ? rust : steel, none ) );
        mesh.Append( Mesh3D::Beam( place( 2 ), {}, 0.045, steel, none ) );
        mesh.Append( Mesh3D::Beam( place( 6 ), place( 6 ) * 0.35, 0.045, steel, none ) );
        return mesh;
    }

    Mesh3D Barge() // of the blockade: a long spine loaded with containers, its bridge at the back
    {
        const Color_d amber{ 0.52, 0.34, 0.13 };
        auto mesh{ Mesh3D::Box( -0.95, 0.85, -0.10, 0.10, -0.10, 0.08, steel, dark, none ) };
        for( int i{ 0 }; i < 4; i++ )
            for( const auto side : { -1.0, 1.0 } )
                mesh.Append( Mesh3D::Box( -0.55 + 0.32 * i, -0.28 + 0.32 * i, side > 0 ? 0.12 : -0.34, side > 0 ? 0.34 : -0.12, -0.13, 0.15, Hash( i, side ) < 0.45 ? amber : steel, dark, none ) );
        mesh.Append( Mesh3D::Box( -0.92, -0.62, -0.22, 0.22, -0.05, 0.34, steel, dark, none ) );
        mesh.Append( Mesh3D::Extrusion( { { 0.72, -0.20 }, { 1.05, 0 }, { 0.72, 0.20 } }, -0.10, 0.12, steel, dark, none ) );
        for( const auto side : { -0.16, 0.16 } )
            mesh.Append( Mesh3D::Lathe( { { -1.14, 0.11 }, { -0.95, 0.06 } }, 6, side, 0, [ & ]( const int, const int ) { return dark; }, none ) );
        return mesh;
    }
}


Scenery::Scenery()
    : m_barge{ Barge() }
{
    for( int i{ 0 }; i < 4; i++ )
        m_rocks.emplace_back( Rock( i + 1.0 ) );
    m_wrecks = { Ribs(), Container(), BrokenRing() };
}


Backdrop::Landmark Scenery::Planet( const View & _view )
{
    // closer and closer: a dot of light behind the blockade, then the whole horizon. In stage 1 (the last one: the foreman), stage 2 (the warden), free play:
    struct Step { double u, v, radius; };
    static constexpr std::array< Step, 13 > steps{ {
        { 0.790, 0.270, 26 }, { 0.792, 0.272, 31 }, { 0.795, 0.275, 37 }, { 0.798, 0.278, 44 }, { 0.802, 0.282, 53 }, { 0.806, 0.288, 66 },
        { 0.850, 0.760, 215 }, { 0.880, 0.810, 290 }, { 0.910, 0.880, 380 }, { 0.940, 0.960, 480 }, { 0.970, 1.060, 600 }, { 0.980, 1.260, 800 },
        { 0.930, 1.130, 640 } } };
    const auto & step{ steps.at( static_cast< size_t >( std::clamp( _view.progress, 0, freePlay ) ) ) };
    const auto large{ step.radius > 100 };
    const auto sway{ large ? 34.0 : 14.0 }; // so far away that it hardly moves
    const Vector drift{ -sway * std::sin( _view.travel.u * 0.00016 ), -sway * std::sin( _view.travel.v * 0.00016 ) };
    const Vector place{ ( step.u - 0.5 ) * _view.sky.u, ( step.v - 0.5 ) * _view.sky.v };
    return { _view.screen * 0.5 + place + drift * _view.closeness, step.radius * _view.closeness, _view.presence };
}


void Scenery::DrawFar( const View & _view, const LightField & _lights, MeshBatch & _meshes, SpriteBatch & _sprites ) const
{
    if( _view.presence <= 0.01 )
        return;
    if( _view.progress <= lastOfStage1 )
        _AddFleet( _view, _meshes, _sprites );
    _AddDrifters( _view, _lights, _meshes );
    _meshes.Flush( _view.screen );
    _sprites.Flush( _view.screen );
}


void Scenery::_AddDrifters( const View & _view, const LightField & _lights, MeshBatch & _meshes ) const
{
    // the farther, the slower, the smaller and the more lost in the haze; the belt of stage 2 is full of them
    struct Layer { double parallax, cell, radius, haze; };
    static constexpr std::array< Layer, 3 > layers{ { { 0.16, 430, 13, 0.74 }, { 0.30, 620, 26, 0.58 }, { 0.44, 980, 38, 0.56 } } };
    const auto crowd{ _view.progress <= lastOfStage1 ? 0.30 + 0.05 * _view.progress : ( _view.progress >= freePlay ? 0.70 : 0.62 + 0.05 * ( _view.progress - lastOfStage1 ) ) };
    const auto center{ _view.screen * 0.5 };
    for( size_t depth{ 0 }; depth < layers.size(); depth++ ) {
        const auto & layer{ layers.at( depth ) };
        const auto origin{ _view.travel * layer.parallax };
        const auto half{ center * ( 1 / _view.closeness ) + Vector{ layer.radius * 3, layer.radius * 3 } };
        const auto cell{ [ & ]( const double _value ) { return static_cast< int >( std::floor( _value / layer.cell ) ); } };
        for( int y{ cell( origin.v - half.v ) }; y <= cell( origin.v + half.v ); y++ )
            for( int x{ cell( origin.u - half.u ) }; x <= cell( origin.u + half.u ); x++ ) {
                const auto h{ [ & ]( const double _salt ) { return Hash( x + _view.progress * 13, y - _view.progress * 7, static_cast< double >( depth ) * 17 + _salt ); } }; // another field at every mission
                if( h( 1 ) > crowd )
                    continue;
                const auto wreck{ h( 2 ) < ( _view.progress <= lastOfStage1 ? 0.32 : 0.14 ) };
                const auto radius{ layer.radius * ( 0.45 + 1.25 * h( 3 ) * h( 3 ) ) * ( wreck ? 1.35 : 1 ) * _view.closeness };
                const Vector place{ ( x + 0.15 + 0.7 * h( 4 ) ) * layer.cell, ( y + 0.15 + 0.7 * h( 5 ) ) * layer.cell };
                const auto position{ center + ( place - origin ) * _view.closeness };
                const auto & models{ wreck ? m_wrecks : m_rocks };
                const auto & model{ models.at( static_cast< size_t >( h( 6 ) * static_cast< double >( models.size() ) ) ) };
                const auto spin{ ( h( 7 ) - 0.5 ) * 0.34 };
                const auto pose{ MeshBatch::Pose::Tumbling( position, h( 8 ) * Maths::Pi2 + _view.seconds * spin, h( 9 ) * Maths::Pi2 + _view.seconds * spin * 0.6, radius ) };
                const auto haze{ layer.haze };
                _meshes.Add( model, pose, _lights.Around( position, radius ), {}, { ( 1 - haze ) * 0.85, { _view.haze.r * haze * 0.55, _view.haze.g * haze * 0.55, _view.haze.b * haze * 0.55 }, _view.presence } );
            }
    }
}


void Scenery::_AddFleet( const View & _view, MeshBatch & _meshes, SpriteBatch & _sprites ) const
{
    // the blockade, between the player and the planet: closer at every mission, and one more of its barges in flames
    struct Ship { double u, v, size, heading; };
    static constexpr std::array< Ship, 7 > ships{ { { 0.70, 0.215, 1.0, 2.95 }, { 0.865, 0.330, 1.2, 3.05 }, { 0.615, 0.150, 0.75, 2.90 }, { 0.940, 0.215, 0.85, 3.20 }, { 0.755, 0.390, 0.80, 2.85 }, { 0.530, 0.235, 0.62, 3.00 }, { 0.845, 0.135, 0.62, 3.10 } } };
    using eShape = SpriteBatch::eShape;
    const auto closer{ 23 + 6.0 * _view.progress };
    const Vector drift{ -46 * std::sin( _view.travel.u * 0.00022 ), -30 * std::sin( _view.travel.v * 0.00022 ) };
    for( size_t i{ 0 }; i < ships.size(); i++ ) {
        const auto & ship{ ships.at( i ) };
        const auto burning{ static_cast< int >( i ) < _view.progress };
        const auto sway{ std::sin( _view.seconds * 0.11 + static_cast< double >( i ) * 1.7 ) };
        const auto position{ _view.screen * 0.5 + Vector{ ( ship.u - 0.5 ) * _view.sky.u, ( ship.v - 0.5 ) * _view.sky.v } + ( drift * ( 0.6 + 0.5 * ship.size ) + Vector{ sway * 5, sway * 2 } ) * _view.closeness };
        const auto scale{ closer * ship.size * _view.closeness };
        const auto pose{ MeshBatch::Pose::Flying( position, ship.heading + ( burning ? 0.35 * sway : 0.0 ), burning ? 0.5 + 0.3 * sway : 0.12 * sway, scale ) };
        const auto haze{ 0.62 - 0.05 * _view.progress };
        const std::vector< LightField::Light > fire{ { position + Vector{ 0, -scale * 0.6 }, { 1, 0.45, 0.14 }, scale * 4, 30 } };
        _meshes.Add( m_barge, pose, burning ? fire : std::vector< LightField::Light >{}, {}, { ( 1 - haze ) * 0.8, { _view.haze.r * haze * 0.6, _view.haze.g * haze * 0.6, _view.haze.b * haze * 0.6 }, _view.presence } );
        const auto light{ [ & ]( const Vector3 & _where, const double _size, const Color_d & _color, const double _intensity ) {
                _sprites.Light( eShape::glow, pose.Project( _where ), { _size * scale, _size * scale }, 0, _color, _intensity * _view.presence );
            } };
        if( !burning ) {
            const auto blink{ std::fmod( _view.seconds * 0.55 + Hash( static_cast< double >( i ), 3 ), 1.0 ) < 0.12 ? 1.0 : 0.12 };
            light( { 0.95, 0, 0.12 }, 0.13, { 1, 0.25, 0.18 }, 1.1 * blink );
            light( { -0.78, 0, 0.40 }, 0.10, { 1, 0.85, 0.55 }, 0.75 ); // the bridge
            for( const auto side : { -0.16, 0.16 } )
                light( { -1.22, side, 0 }, 0.22, { 1, 0.52, 0.18 }, 0.55 + 0.08 * sway );
            continue;
        }
        for( int k{ 0 }; k < 3; k++ ) { // the fires, and the smoke they leave
            const auto flicker{ 0.75 + 0.25 * std::sin( _view.seconds * ( 7 + k * 2.3 ) + static_cast< double >( i ) * 3 + k ) };
            const Vector3 where{ -0.45 + 0.5 * k, k % 2 == 0 ? 0.18 : -0.15, 0.15 };
            light( where, 0.34, { 1, 0.42, 0.12 }, 0.62 * flicker );
            light( where, 0.12, { 1, 0.80, 0.45 }, 1.1 * flicker );
            for( int puff{ 0 }; puff < 4; puff++ ) {
                const auto t{ std::fmod( _view.seconds * 0.10 + puff * 0.25 + k * 0.09, 1.0 ) };
                const auto size{ scale * ( 0.14 + 0.42 * t ) };
                _sprites.Add( { eShape::smoke, pose.Project( where ) + Vector{ 0.9, -0.55 } * ( scale * 1.9 * t ), { size, size }, t * 2 + k,
                    { 0.10 + 0.32 * ( 1 - t ) * ( 1 - t ), 0.07 + 0.12 * ( 1 - t ) * ( 1 - t ), 0.07, 0.34 * ( 1 - t ) * std::min( t * 6, 1.0 ) * _view.presence }, puff * 0.21 + k * 0.33 } );
            }
        }
    }
}


void Scenery::AddNear( const View & _view, SpriteBatch & _sprites ) const
{
    // rare, out of focus, and never where the fight is: they fade away before they get close to the ship
    constexpr double parallax{ 1.75 }, cell{ 1900 };
    const auto center{ _view.screen * 0.5 };
    const auto origin{ _view.travel * parallax };
    const auto index{ []( const double _value ) { return static_cast< int >( std::floor( _value / cell ) ); } };
    const auto chance{ _view.progress <= lastOfStage1 ? 0.35 : 0.60 };
    for( int y{ index( origin.v - center.v - 400 ) }; y <= index( origin.v + center.v + 400 ); y++ )
        for( int x{ index( origin.u - center.u - 400 ) }; x <= index( origin.u + center.u + 400 ); x++ ) {
            const auto h{ [ & ]( const double _salt ) { return Hash( x + _view.progress * 13, y - _view.progress * 7, 91 + _salt ); } };
            if( h( 1 ) > chance )
                continue;
            const auto radius{ 80 + 130 * h( 2 ) };
            const auto offset{ Vector{ ( x + h( 3 ) ) * cell, ( y + h( 4 ) ) * cell } - origin };
            const auto clear{ std::clamp( ( offset.Distance() - radius * 0.7 - 270 ) / 190, 0.0, 1.0 ) };
            if( clear <= 0 )
                continue;
            _sprites.Add( { SpriteBatch::eShape::boulder, center + offset, { radius, radius * ( 0.7 + 0.3 * h( 5 ) ) }, 0,
                { 0.035 + _view.haze.r * 0.10, 0.035 + _view.haze.g * 0.10, 0.04 + _view.haze.b * 0.10, 0.62 * clear * _view.presence }, h( 6 ) } );
        }
}

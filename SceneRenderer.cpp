#include "SceneRenderer.h"

#include "Mesh3D.h"


namespace
{
    constexpr double haloRadiusFactor{ 7 }; // attractor halo extent, in body radii

    // moves a mesh built along the x axis to _origin, its x axis along _axis, turning around it
    std::function< Vector3( const Vector3 & ) > Placement( const Vector3 & _origin, const Vector3 & _axis, const double _turn )
    {
        const auto reference{ std::abs( _axis.z ) < 0.9 ? Vector3{ 0, 0, 1 } : Vector3{ 1, 0, 0 } };
        const auto side{ _axis.CrossProd( reference ).Normalized() };
        const auto up{ _axis.CrossProd( side ) };
        const auto e2{ side * std::cos( _turn ) + up * std::sin( _turn ) };
        const auto e3{ up * std::cos( _turn ) - side * std::sin( _turn ) };
        return [ = ]( const Vector3 & _v ) { return _origin + _axis * _v.x + e2 * _v.y + e3 * _v.z; };
    }
}


SceneRenderer::SceneRenderer( const Dimension_ui & _screenDimension )
    : m_screen{ static_cast< double >( _screenDimension.width ), static_cast< double >( _screenDimension.height ) }
    , m_screenCenter{ m_screen * 0.5 }
    , m_shipPlace{ m_screenCenter }
    , m_starField{ _screenDimension }
{}


bool SceneRenderer::_Visible( const Vector & _worldPosition, const double _radius ) const
{
    const auto relative{ _worldPosition - m_camera };
    return std::abs( relative.u ) <= m_screenCenter.u + _radius
        && std::abs( relative.v ) <= m_screenCenter.v + _radius;
}


void SceneRenderer::_DrawWarden( const Enemy & _enemy, const NanoVGRenderer::Frame & _frame, const Vector & _translation )
{
    // the sentinel of the belt: a faceted crystal sphere turning slowly, its eye following you, wrapped
    // in a gyroscope of three tumbling rings and a crown of spikes, shielded by a barrier as long as its
    // three pylons (gravity wells, tethered to the core) stand. Once they fall, the barrier drops and the
    // eye burns open.
    // It is drawn as solids (see Mesh3D), in pixels: the pylons orbit on a tilted, precessing plane, in
    // front of and behind the core, and are hit and pull exactly where they are projected.
    const auto & rocket{ _enemy.rocket };
    const auto & boss{ _enemy.boss };
    const auto center{ rocket.position + _translation };
    const auto R{ rocket.dynamic.bodyRadius };
    const auto alive{ _enemy.PylonsAlive() };
    const bool exposed{ alive == 0 };
    const auto health{ exposed ? std::clamp( rocket.shield.value / boss.maxShield, 0.0, 1.0 ) : 1.0 };
    m_wardenAnim += 0.02 + ( Enemy::pylonCount - alive ) * 0.008;
    const auto anim{ m_wardenAnim };
    const Color_d ice{ 0.55, 0.8, 1 };
    const Color_d violet{ 0.72, 0.48, 1 };
    const Color_d accent{ exposed ? Color_d{ 1, 0.35 + 0.35 * health, 0.55 + 0.3 * health } : violet };
    const bool hit{ boss.coreFlash > 0 };

    Scene3D scene{ center, 0, 1, 0, m_lights.Around( center, Enemy::pylonOrbit ) };
    const auto r{ R * 0.85 }; // the sphere
    const auto viewer{ Vector3::Viewer() };
    const auto project{ [ & ]( const Vector3 & _point ) { return scene.ProjectModel( _point ); } };

    // where the eye looks: toward the ship, and a bit toward the viewer
    const auto toShip{ m_shipPlace - center };
    const auto gaze{ ( Vector3{ toShip.u, toShip.v, 0 }.Normalized() * 0.55 + Vector3{ 0, 0, 0.8 } ).Normalized() };

    scene.Add( { 0, 0, -400 }, [ & ]() {
        const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
        _frame.GradientCircle( center, R * 3.2, { accent.r, accent.g, accent.b, 0.2 }, { accent.r, accent.g, accent.b, 0 } );
        for( int i{ 0 }; i < Enemy::pylonCount; i++ ) { // the wells: contracting rings show the pull
            if( !_enemy.PylonAlive( i ) )
                continue;
            const auto position{ _enemy.PylonPosition( i ) + _translation };
            for( int ring{ 0 }; ring < 3; ring++ ) {
                const auto phase{ std::fmod( anim * 0.6 + ring / 3.0, 1.0 ) };
                _frame.StrokeCircle( position, 190 * ( 1 - phase ) + 30, { violet.r, violet.g, violet.b, 0.22 * phase }, 2 );
            }
        }
    } );

    // the track of the pylons, a faint tilted ellipse: its far side below the core, its near side above
    const auto drawTrack{ [ & ]( const bool _front ) {
            std::vector< Position_d > run;
            const auto flush{ [ & ]() {
                    if( run.size() >= 2 )
                        _frame.StrokePolyline( run, { violet.r, violet.g, violet.b, _front ? 0.3 : 0.15 }, 1.5 );
                    run.clear();
                } };
            constexpr int steps{ 72 };
            for( int i{ 0 }; i <= steps; i++ ) {
                const auto point{ _enemy.OrbitPoint( Maths::Pi2 * i / steps ) };
                if( ( point.DotProd( viewer ) >= 0 ) == _front )
                    run.emplace_back( project( point ) );
                else
                    flush();
            }
            flush();
        } };
    scene.Add( { 0, 0, -390 }, [ & ]() { drawTrack( false ); } );
    scene.Add( { 0, 0, 150 }, [ & ]() { drawTrack( true ); } );

    // the core: a faceted crystal sphere, plated, turning slowly; its facets burn once the barrier is down
    const auto spinZ{ anim * 0.12 }, spinX{ 0.35 + 0.2 * std::sin( anim * 0.2 ) };
    scene.Add( Mesh3D::Icosphere( r, [ & ]( const int _face, const Vector3 &, Mesh3D::Face & _out ) {
            const auto variation{ 1.0 + 0.5 * std::fmod( _face * 0.6180339, 1.0 ) };
            const bool plate{ _face % 5 == 0 };
            _out.color = hit ? Color_d{ 0.9, 0.85, 1 } : ( plate ? Color_d{ 0.3, 0.22, 0.5 } : Color_d{ 0.17 * variation, 0.11 * variation, 0.3 * variation } );
            _out.glow = hit ? 0.5 : ( exposed && plate ? 0.45 + 0.25 * std::sin( anim * 6 + _face ) : 0 );
            if( exposed && plate && !hit )
                _out.color = accent;
            _out.edge = { ice.r, ice.g, ice.b, 0.55 };
            _out.edgeWidth = 1.5;
        } ).Transformed( [ & ]( const Vector3 & _v ) { return _v.RotatedZ( spinZ ).RotatedX( spinX ); } ) );

    // the eye, on the sphere where it looks: dim and shuttered under the barrier, burning once exposed
    scene.Add( { 0, 0, 120 }, [ & ]() {
        const auto side{ gaze.CrossProd( Vector3{ 0, 0, 1 } ).Normalized() };
        const auto up{ gaze.CrossProd( side ) };
        const auto eyeRadius{ r * 0.42 };
        const auto circle{ [ & ]( const double _radius, const double _lift ) { // a circle on the sphere around the gaze
                std::vector< Position_d > points;
                for( int i{ 0 }; i < 28; i++ ) {
                    const auto angle{ Maths::Pi2 * i / 28 };
                    points.emplace_back( project( ( gaze * r + ( side * std::cos( angle ) + up * std::sin( angle ) ) * _radius ).Normalized() * ( r + _lift ) ) );
                }
                return points;
            } };
        const auto pulse{ ( std::sin( anim * ( exposed ? 9 : 3 ) ) + 1 ) * 0.5 };
        const Color_d eye{ hit && exposed ? Color_d{ 1, 1, 1 } : ( exposed ? accent : ice ) };
        const auto eyeCenter{ project( gaze * ( r + 1 ) ) };
        {
            const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
            _frame.GradientCircle( eyeCenter, r * ( exposed ? 1.6 + pulse * 0.5 : 0.8 ), { eye.r, eye.g, eye.b, exposed ? 0.55 : 0.25 }, { eye.r, eye.g, eye.b, 0 } );
        }
        _frame.FillPolygon( circle( eyeRadius * 1.25, 1 ), { 0.04, 0.02, 0.08 } );
        _frame.StrokePolygon( circle( eyeRadius * 1.25, 1 ), violet, 3 );
        _frame.FillPolygon( circle( eyeRadius * ( exposed ? 0.8 + pulse * 0.15 : 0.55 ), 2 ), eye.Lit( exposed ? 2.4 : 1.5 ) );
        _frame.FillPolygon( circle( eyeRadius * 0.28, 3 ), { 0.05, 0.03, 0.08 } ); // the pupil
        if( exposed )
            for( int i{ 0 }; i < 12; i++ ) { // crown of flames
                const auto angle{ anim * 2 + Maths::Pi2 * i / 12 };
                const auto direction{ side * std::cos( angle ) + up * std::sin( angle ) };
                const auto from{ ( gaze * r + direction * eyeRadius * 1.25 ).Normalized() * ( r + 2 ) };
                const auto to{ ( gaze * r + direction * eyeRadius * ( 1.7 + 0.4 * std::sin( anim * 11 + i ) ) ).Normalized() * ( r + 2 ) };
                _frame.Line( project( from ), project( to ), { accent.r, accent.g, accent.b, 0.9 }, 3 );
            }
    } );

    // the crown: eight spikes around a tilted equator
    const auto crownTilt{ 1.15 + 0.2 * std::sin( anim * 0.3 ) }, crownTurn{ anim * 0.2 };
    for( int i{ 0 }; i < 8; i++ ) {
        const auto direction{ Vector3{ std::cos( anim * 0.5 + Maths::Pi2 * i / 8 ), std::sin( anim * 0.5 + Maths::Pi2 * i / 8 ), 0 }.RotatedX( crownTilt ).RotatedY( crownTurn ) };
        scene.Add( Mesh3D::Lathe( { { 0, 13 }, { 92, 0 } }, 4, 0, 0,
                [ & ]( const int, const int _segment ) { return _segment % 2 == 0 ? Color_d{ 0.5, 0.36, 0.8 } : Color_d{ 0.3, 0.2, 0.55 }; }, { ice.r, ice.g, ice.b, 0.85 } )
            .Transformed( Placement( direction * ( r * 0.92 ), direction, 0 ) ) );
    }

    // the gyroscope: three tumbling rings, banded, turning on themselves
    const auto ring{ [ & ]( const double _radius, const double _tube, const double _tiltX, const double _tiltY, const double _spin ) {
            scene.Add( Mesh3D::Torus( _radius, _tube, 24, 5, [ & ]( const int _segment, const int, Mesh3D::Face & _out ) {
                    const bool lit{ _segment % 6 < 3 };
                    _out.color = lit ? Color_d{ 0.45, 0.7, 0.95 } : Color_d{ 0.3, 0.2, 0.55 };
                    _out.glow = exposed && lit ? 0.35 : 0.1;
                    _out.edge = { ice.r, ice.g, ice.b, 0.5 };
                    _out.edgeWidth = 1;
                } ).Transformed( [ & ]( const Vector3 & _v ) { return _v.RotatedZ( _spin ).RotatedX( _tiltX ).RotatedY( _tiltY ); } ) );
        } };
    ring( r * 1.35, 5, 0.9 + 0.3 * std::sin( anim * 0.4 ), anim * 0.35, -anim * 1.2 );
    ring( r * 1.6, 4, -0.7, 0.6 + anim * 0.5, anim * 1.8 );
    ring( r * 1.9, 3, 1.4 + 0.2 * std::sin( anim * 0.27 ), -anim * 0.25, anim * 0.9 );

    // the barrier, up while a pylon stands; flashing white when shot: a translucent sphere with a turning lattice
    if( !exposed )
        scene.Add( { 0, 0, 230 }, [ & ]() {
            const auto radius{ R * 1.65 };
            const auto first{ viewer.CrossProd( Vector3{ 1, 0, 0 } ).Normalized() };
            const auto second{ viewer.CrossProd( first ).Normalized() };
            std::vector< Position_d > silhouette; // what the sphere looks like along the view
            for( int i{ 0 }; i < 48; i++ )
                silhouette.emplace_back( project( ( first * std::cos( Maths::Pi2 * i / 48 ) + second * std::sin( Maths::Pi2 * i / 48 ) ) * radius ) );
            const auto barrier{ hit ? Color_d{ 1, 1, 1, 0.95 } : Color_d{ violet.r, violet.g, violet.b, 0.45 } };
            _frame.FillPolygon( silhouette, { violet.r, violet.g, violet.b, hit ? 0.28 : 0.07 } );
            _frame.StrokePolygon( silhouette, barrier, hit ? 5 : 2 );
            for( int great{ 0 }; great < 3; great++ ) // the lattice: great circles, the near half brighter
                for( const bool front : { false, true } ) {
                    std::vector< Position_d > run;
                    const auto flush{ [ & ]() {
                            if( run.size() >= 2 )
                                _frame.StrokePolyline( run, { barrier.r, barrier.g, barrier.b, barrier.a * ( front ? 0.6 : 0.2 ) }, hit ? 3 : 1.5 );
                            run.clear();
                        } };
                    for( int i{ 0 }; i <= 48; i++ ) {
                        const auto angle{ Maths::Pi2 * i / 48 };
                        const auto point{ Vector3{ std::cos( angle ), std::sin( angle ), 0 }.RotatedX( 0.5 + great * 1.0 ).RotatedY( anim * 0.3 + great * 0.8 ) * radius };
                        if( ( point.DotProd( viewer ) >= 0 ) == front )
                            run.emplace_back( project( point ) );
                        else
                            flush();
                    }
                    flush();
                }
        } );

    // the pylons: crystal obelisks tumbling on their long axis, tethered to the core, wearing a ring of remaining hull
    for( int i{ 0 }; i < Enemy::pylonCount; i++ ) {
        const auto space{ _enemy.PylonSpace( i ) };
        const auto index{ static_cast< size_t >( i ) };
        const auto position{ project( space ) };
        const auto depth{ space.DotProd( viewer ) / Enemy::pylonOrbit }; // -1 far .. 1 near: the size, the brightness
        const auto scale{ 1 + 0.15 * depth };
        if( !_enemy.PylonAlive( i ) ) { // a smoldering stump
            scene.Add( space, [ &, position, scale, i ]() {
                const auto flicker{ 0.5 + 0.5 * std::sin( anim * 8 + i * 2 ) };
                _frame.FillCircle( position, 9 * scale, { 0.12, 0.08, 0.15 } );
                _frame.FillCircle( position, 4 * scale, { 1, 0.4, 0.2, 0.4 + 0.4 * flicker } );
            } );
            continue;
        }
        const auto radial{ space.Normalized() };
        const auto surface{ radial * r };
        scene.Add( ( space + surface ) * 0.5, [ &, space, surface, i ]() {
            {
                const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
                _frame.Line( project( space ), project( surface ), { violet.r, violet.g, violet.b, 0.35 }, 7 );
            }
            _frame.Line( project( space ), project( surface ), { ice.r, ice.g, ice.b, 0.7 }, 2 );
            for( int bead{ 0 }; bead < 3; bead++ ) { // energy flowing to the core
                const auto t{ std::fmod( anim * 0.7 + bead / 3.0 + i * 0.3, 1.0 ) };
                _frame.FillCircle( project( space + ( surface - space ) * t ), 3.2, Color_d{ 0.8, 0.85, 1, 0.9 }.Lit( 2.2 ) );
            }
        } );
        const bool flash{ boss.pylonFlash.at( index ) > 0 };
        scene.Add( Mesh3D::Lathe( { { -46 * scale, 0 }, { -30 * scale, 18 * scale }, { 28 * scale, 18 * scale }, { 46 * scale, 0 } }, 6, 0, 0,
                [ & ]( const int _band, const int _segment ) {
                    return flash ? Color_d{ 1, 1, 1 } : ( _segment % 2 == 0 ? Color_d{ 0.45, 0.7, 0.95 } : ( _band == 1 ? Color_d{ 0.3, 0.2, 0.55 } : Color_d{ 0.36, 0.3, 0.7 } ) );
                }, flash ? Color_d{ 1, 1, 1, 0.9 } : Color_d{ ice.r, ice.g, ice.b, 0.8 } ).Glowing( flash ? 0.6 : 0.2 )
            .Transformed( Placement( space, radial, anim * 1.5 + i * 2.1 ) ) );
        const auto ratio{ std::clamp( boss.pylonShield.at( index ) / boss.pylonMax, 0.0, 1.0 ) };
        scene.Add( space + Vector3{ 0, 0, 40 }, [ &, position, scale, flash, ratio, i ]() {
            const Color_d body{ flash ? Color_d{ 1, 1, 1 } : ice };
            {
                const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
                _frame.GradientCircle( position, ( 36 + 6 * std::sin( anim * 5 + i ) ) * scale, { body.r, body.g, body.b, flash ? 0.8 : 0.4 }, { body.r, body.g, body.b, 0 } );
            }
            _frame.StrokeArc( position, 42 * scale, -Maths::Pi * 0.5, -Maths::Pi * 0.5 + Maths::Pi2 * ratio, { 1, 0.75 + 0.2 * ratio, 1, 0.8 }, 3 );
        } );
    }

    scene.Draw( _frame );
}


void SceneRenderer::_DrawForeman( const Enemy & _enemy, const NanoVGRenderer::Frame & _frame, const Vector & _translation )
{
    // a guild mining barge, a real piece of heavy machinery: a steel hull with ore hoppers and a bridge,
    // two outrigger pods, and a bore head at its bow (a fluted drill spinning in a gyroscope of three
    // cutter rings). Its thrusters are small and where the real exhaust leaves: a main engine bell at the
    // stern, its glowing heart being the rear core (the weak spot), and four attitude nozzles on the pods.
    // The core's armor petals close over it, tremble while the vent warms up, and open when it is exposed.
    // Damage shows: cracks, fires, lost hoppers, a broken ring, a hotter hull.
    // It is drawn as solids (see Mesh3D), in body radii: the ground plane is the game's, so the core and
    // the nozzles are where the core is hit and where the exhaust comes out.
    const auto & rocket{ _enemy.rocket };
    const auto & boss{ _enemy.boss };
    const auto center{ rocket.position + _translation };
    const auto R{ rocket.dynamic.bodyRadius };
    const auto health{ std::clamp( rocket.shield.value / boss.maxShield, 0.0, 1.0 ) };
    const auto head{ rocket.orientation + Maths::Pi }; // the head faces the opposite way of the stern
    m_foremanAnim += 0.03 + ( 1 - health ) * 0.03;
    const auto anim{ m_foremanAnim };
    const auto core{ _enemy.CorePosition() + _translation };
    Scene3D scene{ center, head, R, 0.04 * std::sin( anim * 0.4 ), m_lights.Around( center, R * 2 ) };
    const auto project{ [ & ]( const Vector3 & _point ) { return scene.ProjectModel( _point ); } };

    // the real exhaust anchors (see Rocket::RefreshGeometry), in the model space: x toward the head, in body radii
    const auto forward{ Vector::From( head, 1 ) };
    const auto across{ Vector::From( head + Maths::PiHalf, 1 ) };
    const auto toModel{ [ & ]( const Vector & _offset ) {
            return Vector3{ ( _offset.u * forward.u + _offset.v * forward.v ) / R, ( _offset.u * across.u + _offset.v * across.v ) / R, 0 };
        } };
    const auto directionToModel{ [ & ]( const double _angle ) { return Vector3{ std::cos( _angle - head ), std::sin( _angle - head ), 0 }; } };

    // guild amber and steel, the hull heating up as it fails:
    const auto heat{ 1 - health };
    const Color_d amber{ 1, 0.3 + health * 0.4, 0.15 + health * 0.1 };
    const Color_d edge{ amber.r, amber.g, amber.b, 0.85 };
    const Color_d edgeSoft{ amber.r, amber.g, amber.b, 0.4 };
    const Color_d hullDark{ 0.08 + heat * 0.08, 0.07, 0.07 };
    const Color_d deck{ 0.24 + heat * 0.16, 0.26 - heat * 0.08, 0.3 - heat * 0.14 };
    const Color_d hullSide{ 0.13 + heat * 0.1, 0.14 - heat * 0.04, 0.17 - heat * 0.07 };
    const Color_d steel{ 0.4, 0.43, 0.48 };
    const Color_d amberPlate{ 0.62, 0.38, 0.12 };
    const Color_d hazard{ 0.95, 0.62, 0.12 };
    const Color_d lit{ 1, 0.85, 0.55 };
    const Color_d none{ 0, 0, 0, 0 };

    scene.Add( { 0, 0, -3 }, [ & ]() {
        const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
        _frame.GradientCircle( center, R * 2.1, { amber.r, amber.g, amber.b, 0.14 + heat * 0.08 }, { amber.r, amber.g, amber.b, 0 } );
    } );

    // the hull: keel, armored hull, an amber armor plate at the bow, the spine
    scene.Add( Mesh3D::Extrusion( { { 0.9, 0 }, { 0.6, 0.4 }, { 0.15, 0.52 }, { -0.5, 0.52 }, { -0.7, 0.34 }, { -0.7, -0.34 }, { -0.5, -0.52 }, { 0.15, -0.52 }, { 0.6, -0.4 } },
        -0.16, 0.04, hullDark, hullDark, edgeSoft, 1.5 ) );
    scene.Add( Mesh3D::Extrusion( { { 1.0, 0 }, { 0.7, 0.46 }, { 0.2, 0.6 }, { -0.5, 0.6 }, { -0.76, 0.4 }, { -0.76, -0.4 }, { -0.5, -0.6 }, { 0.2, -0.6 }, { 0.7, -0.46 } },
        0.04, 0.26, deck, hullSide, edge, 2.5 ) );
    scene.Add( Mesh3D::Extrusion( { { 0.97, 0 }, { 0.7, 0.42 }, { 0.54, 0.44 }, { 0.54, -0.44 }, { 0.7, -0.42 } }, 0.26, 0.32, amberPlate, hullSide, edge, 2 ) );
    scene.Add( Mesh3D::Extrusion( { { 0.5, 0 }, { 0.38, 0.16 }, { -0.36, 0.2 }, { -0.56, 0.14 }, { -0.56, -0.14 }, { -0.36, -0.2 }, { 0.38, -0.16 } },
        0.26, 0.42, steel, hullSide, edge, 2 ) );

    // deck lights along the hull edge, battle damage on the deck
    scene.Add( { 0, 0, 0.28 }, [ & ]() {
        for( int i{ 0 }; i < 6; i++ ) {
            const auto x{ 0.3 - i * 0.14 };
            for( const auto side : { -1.0, 1.0 } )
                _frame.FillCircle( project( { x, side * 0.57, 0.26 } ), 2, { lit.r, lit.g, lit.b, 0.4 + 0.5 * ( std::fmod( anim * 0.8 - i * 0.15, 1.0 ) < 0.2 ? 1 : 0 ) } );
        }
        for( const auto side : { -1.0, 1.0 } ) // the engine room vents, glowing hotter as the hull fails
            for( int i{ 0 }; i < 4; i++ ) {
                const auto x{ -0.62 + i * 0.07 };
                _frame.Line( project( { x, side * 0.3, 0.26 } ), project( { x + 0.04, side * 0.5, 0.26 } ), { 0.05, 0.04, 0.04, 0.9 }, 3 );
                _frame.Line( project( { x, side * 0.3, 0.26 } ), project( { x + 0.04, side * 0.5, 0.26 } ), { 1, 0.4 + 0.3 * health, 0.1, 0.25 + 0.6 * heat }, 1.5 );
            }
        if( boss.phase >= 1 ) {
            const Color_d crack{ 1, 0.35, 0.1, 0.9 };
            const std::vector< std::vector< Vector3 > > cracks{ { { 0.86, 0.1, 0.32 }, { 0.74, 0.2, 0.32 }, { 0.68, 0.13, 0.32 }, { 0.56, 0.26, 0.32 } },
                { { -0.48, -0.55, 0.26 }, { -0.38, -0.44, 0.26 }, { -0.44, -0.3, 0.26 } } };
            for( const auto & line : cracks )
                for( size_t i{ 0 }; i + 1 < line.size(); i++ )
                    _frame.Line( project( line.at( i ) ), project( line.at( i + 1 ) ), crack, 2 );
        }
    } );

    // the ore hoppers on the deck, two of them open on glowing ore; the damage costs some, and sets the places on fire
    for( int i{ 0 }; i < 4; i++ ) {
        const auto x{ i / 2 == 0 ? 0.24 : -0.14 };
        const auto y{ i % 2 == 0 ? -0.38 : 0.38 };
        const bool lost{ ( i == 1 && boss.phase >= 1 ) || ( i == 2 && boss.phase >= 2 ) };
        if( lost ) {
            scene.Add( { x, y, 0.32 }, [ &, x, y, i ]() {
                const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
                const auto flicker{ 0.5 + 0.5 * std::sin( anim * 9 + i * 2.1 ) };
                _frame.GradientCircle( project( { x, y, 0.32 } ), R * ( 0.22 + 0.08 * flicker ), { 1, 0.55, 0.15, 0.65 }, { 1, 0.3, 0.1, 0 } );
                _frame.FillCircle( project( { x, y, 0.27 } ), R * 0.1, { 0.08, 0.05, 0.04 } ); // the scorched socket
                for( int k{ 0 }; k < 3; k++ ) { // flames licking up
                    const auto height{ 0.18 + 0.12 * ( 0.5 + 0.5 * std::sin( anim * 11 + i + k * 2.3 ) ) };
                    const Vector3 base{ x + ( k - 1 ) * 0.05, y, 0.28 };
                    _frame.Line( project( base ), project( { base.x, base.y, base.z + height } ), { 1, 0.5 + 0.2 * k, 0.15, 0.8 }, 3 - k * 0.6 );
                }
            } );
            continue;
        }
        const bool ore{ i == 0 || i == 3 };
        scene.Add( Mesh3D::Box( x - 0.15, x + 0.15, y - 0.12, y + 0.12, 0.26, 0.4, ore ? hullSide : steel, hullSide, edge, 1.5 ) );
        if( ore )
            scene.Add( Mesh3D::Box( x - 0.11, x + 0.11, y - 0.08, y + 0.08, 0.4, 0.405, amber, amber, none ).Glowing( 0.7 + 0.2 * std::sin( anim * 3 + i ) ) );
    }

    // the bridge at the stern of the spine, its windows lit, a mast with a beacon
    scene.Add( Mesh3D::Box( -0.54, -0.3, -0.17, 0.17, 0.42, 0.6, steel, hullSide, edge, 2 ) );
    scene.Add( Mesh3D::Box( -0.3, -0.29, -0.14, 0.14, 0.5, 0.56, lit, lit, none ).Glowing( 1 ) );
    scene.Add( Mesh3D::Beam( { -0.44, 0, 0.6 }, { -0.44, 0, 0.88 }, 0.015, steel, edgeSoft, 1 ) );
    scene.Add( { -0.44, 0, 0.88 }, [ & ]() {
        if( std::fmod( anim, 2 ) < 1 ) {
            const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
            _frame.GradientCircle( project( { -0.44, 0, 0.88 } ), 12, { 1, 0.2, 0.15, 0.9 }, { 1, 0.1, 0.1, 0 } );
        }
    } );

    // the outrigger pods along the flanks, a hazard band around their middle, running lights at their bows
    for( const auto side : { -1.0, 1.0 } ) {
        for( const auto x : { 0.08, -0.48 } )
            scene.Add( Mesh3D::Box( x - 0.06, x + 0.06, std::min( side * 0.56, side * 0.8 ), std::max( side * 0.56, side * 0.8 ), 0.0, 0.14, steel, hullSide, edgeSoft, 1.5 ) );
        scene.Add( Mesh3D::Lathe( { { 0.66, 0.03 }, { 0.54, 0.12 }, { 0.12, 0.12 }, { -0.12, 0.12 }, { -0.56, 0.12 }, { -0.64, 0.05 } }, 8, side * 0.86, 0.04,
            [ & ]( const int _band, const int _segment ) { return _band == 2 ? ( _segment % 2 == 0 ? hazard : hullDark ) : ( _band == 0 || _band == 4 ? steel : hullSide ); }, edgeSoft ) );
        scene.Add( { 0.66, side * 0.86, 0.04 }, [ &, side ]() {
            if( std::fmod( anim + ( side > 0 ? 0.5 : 0 ), 2 ) < 1 ) {
                const auto light{ project( { 0.67, side * 0.86, 0.04 } ) };
                {
                    const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
                    _frame.GradientCircle( light, 14, { 1, 0.15, 0.1, 0.8 }, { 1, 0.1, 0.1, 0 } );
                }
                _frame.FillCircle( light, 3.5, { 1, 0.2, 0.15 } );
            }
        } );
        if( boss.phase >= 2 ) // a pod smoldering
            scene.Add( { -0.2, side * 0.86, 0.16 }, [ &, side ]() {
                const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
                const auto flicker{ 0.5 + 0.5 * std::sin( anim * 7 + side * 2 ) };
                _frame.GradientCircle( project( { -0.2, side * 0.86, 0.16 } ), R * 0.2, { 1, 0.4, 0.1, 0.3 + 0.3 * flicker }, { 1, 0.3, 0.1, 0 } );
            } );
    }

    // the four attitude nozzles, exactly at the rotators' exhaust anchors and along their thrust: a small bell
    // each, its mouth warming up with the thrust (the real exhaust particles come out of it)
    for( const auto pair : { Rocket::Rotator::left, Rocket::Rotator::right } )
        for( const auto side : { Rocket::Rotator::left, Rocket::Rotator::right } ) {
            const auto & anchor{ rocket.dynamic.rotators.at( pair ).at( side ) };
            const auto mouth{ toModel( anchor.position ) };
            const auto direction{ directionToModel( anchor.orientation ) };
            const auto thrust{ std::clamp( std::abs( rocket.rotator.thrust.at( pair ) ) / std::max( rocket.rotator.power, 1e-9 ), 0.0, 1.0 ) };
            constexpr double length{ 0.17 };
            scene.Add( Mesh3D::Lathe( { { 0, 0.05 }, { 0.06, 0.06 }, { length, 0.1 } }, 8, 0, 0,
                [ & ]( const int, const int _segment ) { return _segment % 2 == 0 ? steel : hullSide; }, edge )
                .Transformed( Placement( mouth - direction * length, direction, 0 ) ) );
            scene.Add( mouth, [ &, mouth, thrust ]() {
                const auto position{ project( mouth ) };
                _frame.FillCircle( position, R * 0.07, { 0.1 + 0.9 * thrust, 0.06 + 0.5 * thrust, 0.05 + 0.1 * thrust } );
                if( thrust > 0 ) {
                    const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
                    _frame.GradientCircle( position, R * ( 0.1 + 0.12 * thrust ), { 1, 0.55, 0.2, 0.25 + 0.35 * thrust }, { 1, 0.3, 0.1, 0 } );
                }
            } );
        }

    // the main engine at the stern: a housing, and a bell opening exactly where the main exhaust leaves; the core is its heart
    const auto engineMouth{ toModel( rocket.dynamic.engine.position ) };
    scene.Add( Mesh3D::Extrusion( { { -0.6, 0.42 }, { -0.82, 0.32 }, { -0.82, -0.32 }, { -0.6, -0.42 } }, -0.12, 0.22, deck, hullSide, edge, 2 ) );
    scene.Add( Mesh3D::Lathe( { { -0.78, 0.26 }, { engineMouth.x + 0.07, 0.3 }, { engineMouth.x, 0.4 } }, 16, 0, 0,
        [ & ]( const int _band, const int _segment ) { return _band == 1 ? ( _segment % 2 == 0 ? hazard : hullDark ) : steel; }, edge ) );
    const auto engineThrust{ std::clamp( std::abs( rocket.engine.thrust ) / std::max( rocket.engine.power, 1e-9 ), 0.0, 1.0 ) };

    // the bore head: a collar with hazard bands, the fluted drill spinning in it
    constexpr double boreX{ 1.1 }, boreZ{ 0.17 };
    scene.Add( Mesh3D::Lathe( { { 0.88, 0.2 }, { 0.96, 0.25 }, { 1.06, 0.25 }, { 1.12, 0.22 } }, 12, 0, boreZ,
        [ & ]( const int _band, const int _segment ) { return _band == 1 ? ( _segment % 2 == 0 ? hazard : hullDark ) : steel; }, edge ) );
    scene.Add( Mesh3D::Lathe( { { 1.12, 0.21 }, { 1.24, 0.17 }, { 1.36, 0.11 }, { 1.47, 0.04 }, { 1.52, 0 } }, 10, 0, boreZ,
        []( const int, const int _segment ) { return _segment % 2 == 0 ? Color_d{ 0.95, 0.62, 0.2 } : Color_d{ 0.3, 0.2, 0.14 }; },
        { amber.r, amber.g, amber.b, 0.35 }, 0.55, 5, anim * 3 ) );
    // the cutter rings: a gyroscope around the bore head, banded steel and amber, turning on themselves and
    // tumbling around the drill axis; the outer one breaks in the last phase
    const auto ring{ [ & ]( const double _radius, const double _tube, const double _tilt, const double _precession, const double _spin, const bool _broken ) {
            scene.Add( Mesh3D::Torus( _radius, _tube, 24, 5, [ & ]( const int _segment, const int, Mesh3D::Face & _out ) {
                    if( _broken && _segment >= 8 && _segment < 12 ) {
                        _out.color = none;
                        return;
                    }
                    const bool tooth{ _segment % 4 == 0 };
                    const bool band{ _segment % 8 < 4 };
                    _out.color = tooth ? lit : ( band ? Color_d{ amber.r * 0.85, amber.g * 0.85, amber.b * 0.85 } : steel );
                    _out.glow = tooth ? 0.6 : 0.05;
                    _out.edge = edge;
                    _out.edgeWidth = 1;
                } ).Transformed( [ & ]( const Vector3 & _v ) {
                    return _v.RotatedZ( _spin ).RotatedY( Maths::PiHalf + _tilt ).RotatedX( _precession ) + Vector3{ boreX, 0, boreZ };
                } ) );
        } };
    const auto wobble{ 1 + heat };
    ring( 0.36, 0.05, 0.1 * std::sin( anim * 0.7 ) * wobble, 0, anim * 2.2, false );
    ring( 0.48, 0.045, 0.9 + 0.12 * std::sin( anim * 0.5 ) * wobble, anim * 0.35, -anim * 1.4, false );
    ring( 0.6, 0.04, -0.9 + 0.15 * std::sin( anim * 0.33 ) * wobble, -anim * 0.25 + 1.5, anim * 0.9, boss.phase >= 2 );

    scene.AddLast( [ & ]() {
        // the rear core, the heart of the main engine: armored behind six petals, glowing amber while the
        // vent warms up, then exposed (cyan, flashing white when hit) as the petals open
        const bool armored{ boss.vent == 0 };
        const bool warning{ boss.vent == 1 };
        const bool flashing{ boss.coreFlash > 0 };
        const auto target{ boss.vent == 2 ? 1.0 : ( warning ? 0.18 : 0.0 ) };
        m_foremanOpen += ( target - m_foremanOpen ) * 0.15;
        const auto open{ m_foremanOpen };
        const auto pulse{ ( std::sin( m_foremanAnim * ( warning ? 14 : 5 ) ) + 1 ) * 0.5 };
        const auto r{ Enemy::coreRadius };
        const Color_d coreColor{ flashing ? Color_d{ 1, 1, 1 } : ( armored ? Color_d{ 0.45, 0.5, 0.55 } : ( warning ? Color_d{ 1, 0.6, 0.15 } : Color_d{ 0.35, 0.9, 1 } ) ) };
        {
            const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
            if( !armored )
                _frame.GradientCircle( core, r * ( flashing ? 4.5 : ( warning ? 2.5 + pulse * 1.5 : 3 + pulse ) ), { coreColor.r, coreColor.g, coreColor.b, flashing ? 0.7 : 0.4 }, { coreColor.r, coreColor.g, coreColor.b, 0 } );
            if( engineThrust > 0 )
                _frame.GradientCircle( project( engineMouth ), r * ( 1 + engineThrust ), { 1, 0.55, 0.2, 0.3 * engineThrust }, { 1, 0.3, 0.1, 0 } );
        }
        // the lip of the engine bell around it, hazard-striped
        _frame.FillCircle( core, r * 1.2, hullDark );
        for( int k{ 0 }; k < 16; k++ ) {
            const auto angle{ Maths::Pi2 * k / 16 };
            _frame.StrokeArc( core, r * 1.1, angle, angle + Maths::Pi2 / 16, k % 2 == 0 ? Color_d{ hazard.r * 0.8, hazard.g * 0.8, hazard.b * 0.8 } : Color_d{ 0.12, 0.1, 0.1 }, r * 0.16 );
        }
        _frame.StrokeCircle( core, r * 1.2, edge, 2.5 );
        _frame.FillCircle( core, r, { 0.04, 0.08, 0.12 } );
        _frame.FillCircle( core, r * ( flashing ? 0.7 : 0.1 + open * ( 0.35 + pulse * 0.15 ) + ( warning ? 0.15 : 0 ) ), coreColor.Lit( armored ? 1.0 : 2.4 ) );
        // the thin technical rings around the core, counter-turning: visible while armored, faster as the vent warms up,
        // spinning wildly (and breathing, with energy rings collapsing into it) once the core is open
        m_foremanCoreSpin += 0.025 + open * 0.3 + ( warning ? 0.07 : 0.0 );
        {
            const auto spin{ m_foremanCoreSpin };
            const auto strength{ 0.7 + 0.3 * open + ( warning ? 0.25 : 0.0 ) + ( flashing ? 0.4 : 0.0 ) };
            const auto breath{ 1 + open * ( 0.08 + 0.05 * pulse ) };
            const auto tint{ [ & ]( const double _alpha ) { return Color_d{ coreColor.r, coreColor.g, coreColor.b, std::min( _alpha * strength, 1.0 ) }; } };
            const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
            for( int i{ 0 }; i < 3 && open > 0.05; i++ ) { // energy collapsing into the core
                const auto phase{ std::fmod( m_foremanAnim * 1.4 + i / 3.0, 1.0 ) };
                _frame.StrokeCircle( core, r * ( 3.3 - 2.0 * phase ), tint( 0.7 * open * std::sin( phase * Maths::Pi ) ), 2 );
            }
            const auto first{ r * 1.42 * breath }, second{ r * 1.75 * breath }, third{ r * 2.15 * breath };
            _frame.StrokeCircle( core, first, tint( 0.55 ), 1.5 ); // a fine full circle carrying four bright arcs
            for( int i{ 0 }; i < 4; i++ ) {
                const auto angle{ spin * 1.5 + Maths::Pi2 * i / 4 };
                _frame.StrokeArc( core, first, angle, angle + 0.7 + 0.6 * open, tint( 1 ), 3.5 + open );
            }
            for( int i{ 0 }; i < 28; i++ ) { // a dashed one turning the other way
                const auto angle{ -spin * 1.1 + Maths::Pi2 * i / 28 };
                _frame.StrokeArc( core, second, angle, angle + Maths::Pi2 / 56, tint( 1 ), 2 + open );
            }
            _frame.StrokeCircle( core, third, tint( 0.4 ), 1.5 ); // the outer one: ticks, and two satellites
            for( int i{ 0 }; i < 24; i++ ) {
                const auto angle{ spin * 0.6 + Maths::Pi2 * i / 24 };
                const auto length{ i % 6 == 0 ? 0.24 : 0.11 };
                _frame.Line( core + Vector::From( angle, third ), core + Vector::From( angle, third + r * length ), tint( i % 6 == 0 ? 1 : 0.65 ), 1.6 );
            }
            for( int i{ 0 }; i < 2; i++ ) {
                const auto satellite{ core + Vector::From( -spin * 2.2 + Maths::Pi * i, third ) };
                _frame.GradientCircle( satellite, 9, tint( 0.8 ), { coreColor.r, coreColor.g, coreColor.b, 0 } );
                _frame.FillCircle( satellite, 3.2, tint( 1 ) );
            }
        }
        // the armor petals, hinged on the rim: their tips come in to the middle when closed, and sweep outward
        // when open; each is creased along its middle, one half lit and the other in shade
        const auto lightAngle{ std::atan2( -0.35, -0.5 ) };
        for( int k{ 0 }; k < 6; k++ ) {
            const auto angle{ Maths::Pi2 * k / 6 + 0.3 };
            const auto tremble{ warning ? std::sin( m_foremanAnim * 40 + k * 1.7 ) * 1.5 : 0.0 };
            const auto tip{ core + Vector::From( angle, r * ( 0.05 + open * 1.5 ) + tremble ) };
            const auto hingeA{ core + Vector::From( angle - 0.52, r ) }, hingeB{ core + Vector::From( angle + 0.52, r ) };
            const auto hinge{ core + Vector::From( angle, r * 1.02 ) };
            const auto shade{ 0.55 + 0.45 * std::cos( angle - lightAngle ) };
            const auto tone{ [ & ]( const double _k ) { return Color_d{ std::min( steel.r * _k, 1.0 ), std::min( steel.g * _k, 1.0 ), std::min( steel.b * _k, 1.0 ) }; } };
            _frame.FillPolygon( { hingeA, hinge, tip }, tone( shade * 1.35 ) );
            _frame.FillPolygon( { hinge, hingeB, tip }, tone( shade * 0.85 ) );
            _frame.Line( hinge, tip, { 0, 0, 0, 0.35 }, 1 );
            const Color_d outline{ flashing ? Color_d{ 1, 1, 1, 0.9 } : ( warning ? Color_d{ 1, 0.6, 0.15, 0.6 + 0.4 * pulse } : edge ) };
            _frame.StrokePolygon( { hingeA, hingeB, tip }, outline, 2 );
            _frame.FillCircle( core + Vector::From( angle, r * 0.82 * ( 1 - open ) + r * open * 1.1 ), 2.2, { outline.r, outline.g, outline.b, 0.9 } );
        }
        _frame.StrokeCircle( core, r, { coreColor.r, coreColor.g, coreColor.b, 0.9 }, armored ? 5 : 3 );
    } );

    scene.Draw( _frame );
}


void SceneRenderer::_DrawSingularity( const World & _world, const NanoVGRenderer::Frame & _frame, const Vector & _translation )
{
    // a micro black hole in fake 3D: a pure-black event horizon, a tilted accretion disk of Keplerian rings (hot spots
    // orbiting faster inward, the near half passing in front of the horizon, the far half behind it) with the far side's
    // light lensed over and under the hole, and two precessing polar jets; all intensifying toward the collapse
    const auto position{ _world.SingularityPosition() + _translation };
    m_singularityAnim += 0.12;
    const auto anim{ m_singularityAnim };
    const auto progress{ _world.SingularityProgress() };
    m_singularityDust += 0.011 * ( 1 + progress * 0.8 ); // the dust cycles quicker toward the collapse
    const auto intensity{ ( 0.7 + progress * 0.5 ) * 1.3 };
    const auto viewer{ Vector3::Viewer() };
    Scene3D scene{ position, 0, 1 };
    const auto project{ [ & ]( const Vector3 & _point ) { return scene.ProjectModel( _point ); } };

    const auto horizon{ 11 * intensity };
    const auto tilt{ 0.7 + 0.1 * std::sin( anim * 0.15 ) }, turn{ anim * 0.05 };
    const auto axis{ Vector3{ 0, 0, 1 }.RotatedX( tilt ).RotatedZ( turn ) }; // the normal of the disk, the jets' direction
    constexpr int ringCount{ 8 }, ringSteps{ 56 };
    const auto heat{ [ & ]( const double _layer ) { return Color_d{ 1 - _layer * 0.45, 0.7 - _layer * 0.45, 1, 1 }; } }; // white-violet inward, deep violet outward

    scene.Add( { 0, 0, -400 }, [ & ]() {
        const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
        _frame.GradientCircle( position, 180 * intensity * 0.8, { 0.3, 0.12, 0.6, 0.3 + progress * 0.3 }, { 0.08, 0, 0.18, 0 } );
    } );

    // the accretion disk, one half at a time: the far half goes behind the horizon, the near half over it
    const auto drawDisk{ [ & ]( const bool _near ) {
            const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
            for( int k{ 0 }; k < ringCount; k++ ) {
                const auto layer{ k / ( ringCount - 1.0 ) };
                const auto radius{ horizon * ( 1.9 + k * 0.62 ) };
                const auto speed{ 2.6 * std::pow( 1.9 / ( 1.9 + k * 0.62 ), 1.5 ) * ( 1 + progress ) }; // Keplerian: faster inward, faster toward the collapse
                const auto color{ heat( layer ) };
                const auto point{ [ & ]( const double _angle ) { return Vector3{ std::cos( _angle ), std::sin( _angle ), 0 }.RotatedX( tilt ).RotatedZ( turn ) * radius; } };
                for( int i{ 0 }; i < ringSteps; i++ ) {
                    const auto a0{ Maths::Pi2 * i / ringSteps }, a1{ Maths::Pi2 * ( i + 1 ) / ringSteps };
                    if( ( point( ( a0 + a1 ) * 0.5 ).DotProd( viewer ) >= 0 ) != _near )
                        continue;
                    const auto spot{ 0.5 + 0.5 * std::cos( a0 - anim * speed + k * 1.3 ) }; // the hot spots orbiting
                    const auto brightness{ 0.18 + 0.82 * spot * spot };
                    _frame.Line( project( point( a0 ) ), project( point( a1 ) ), Color_d{ color.r, color.g, color.b, brightness * ( 0.85 - layer * 0.35 ) }.Lit( 2 ), 3.2 - layer * 1.6 );
                }
            }
        } };
    scene.Add( { 0, 0, -300 }, [ & ]() { drawDisk( false ); } );

    // the star dust: grains falling in from afar, more and more of them as the collapse nears, along spiraling orbits (mostly in the plane of the disk, some inclined), the fall
    // accelerating (the radius shrinks as 1 - t^2.2, the angle grows as t^2), leaving streaks that lengthen as they speed up
    const auto drawDust{ [ & ]( const bool _near ) {
            constexpr int grains{ 260 };
            const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
            const auto hash{ []( const double _a, const double _b ) { const auto v{ std::sin( _a * 12.9898 + _b * 78.233 ) * 43758.5453 }; return v - std::floor( v ); } };
            const auto crowd{ progress * 1.5 }; // the cloud thickens progressively: every grain has its moment to join, all of them by two thirds of the life
            for( int i{ 0 }; i < grains; i++ ) {
                const auto presence{ std::clamp( ( crowd - hash( i, 9 ) ) * 6, 0.0, 1.0 ) };
                if( presence <= 0 )
                    continue;
                const auto phase{ hash( i, 1 ) + m_singularityDust };
                const auto cycle{ std::floor( phase ) };
                const auto t{ phase - cycle };
                const auto h{ [ & ]( const double _salt ) { return hash( i + cycle * 37, _salt ); } };
                const auto flat{ h( 2 ) < 0.75 }; // in the disk plane, or inclined
                const auto grainTilt{ flat ? tilt + ( h( 3 ) - 0.5 ) * 0.3 : h( 3 ) * Maths::Pi };
                const auto grainTurn{ flat ? turn + ( h( 4 ) - 0.5 ) * 0.3 : h( 4 ) * Maths::Pi2 };
                const auto start{ ( 100 + 150 * h( 5 ) ) * intensity / 1.1 }, end{ horizon * 1.2 };
                const auto angle0{ h( 6 ) * Maths::Pi2 };
                const auto position3{ [ & ]( const double _t ) {
                        const auto radius{ end + ( start - end ) * ( 1 - std::pow( _t, 2.2 ) ) };
                        const auto angle{ angle0 + 5 * _t * _t };
                        return Vector3{ std::cos( angle ), std::sin( angle ), 0 }.RotatedX( grainTilt ).RotatedZ( grainTurn ) * radius;
                    } };
                const auto head{ position3( t ) };
                if( ( head.DotProd( viewer ) >= 0 ) != _near )
                    continue;
                const auto tail{ position3( std::max( t - 0.018, 0.0 ) ) };
                const auto alpha{ std::min( t * 6, 1.0 ) * ( 0.12 + 0.88 * t * t ) * ( _near ? 1 : 0.65 ) * presence };
                const auto color{ heat( 1 - t ) }; // violet from afar, white-hot near the hole
                _frame.Line( project( tail ), project( head ), { color.r, color.g, color.b, alpha }, 0.8 + 1.4 * t );
                _frame.FillCircle( project( head ), 0.7 + 1.1 * t, { 1, 0.95, 1, alpha } );
            }
        } };
    scene.Add( { 0, 0, -250 }, [ & ]() { drawDust( false ); } );

    // the polar jets: beads flowing out along the axis, one toward the viewer and one away
    for( const double side : { -1.0, 1.0 } ) {
        const auto direction{ axis * side };
        scene.Add( direction * 100, [ &, direction ]() {
            const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
            for( int segment{ 0 }; segment < 4; segment++ ) {
                const auto from{ project( direction * ( horizon * 1.2 + segment * horizon * 1.9 ) ) };
                const auto to{ project( direction * ( horizon * 1.2 + ( segment + 1 ) * horizon * 1.9 ) ) };
                _frame.Line( from, to, { 0.55, 0.35, 1, 0.3 - segment * 0.06 }, 9 - segment * 2 );
                _frame.Line( from, to, Color_d{ 0.85, 0.7, 1, 0.65 - segment * 0.14 }.Lit( 2 ), 3.5 - segment * 0.7 );
            }
            for( int bead{ 0 }; bead < 3; bead++ ) {
                const auto t{ std::fmod( anim * 0.35 + bead / 3.0, 1.0 ) };
                _frame.FillCircle( project( direction * ( horizon * 1.2 + t * horizon * 7.6 ) ), 2.6 * ( 1 - t * 0.6 ), { 1, 0.9, 1, 0.9 * ( 1 - t ) } );
            }
        } );
    }

    // the event horizon: it must stay BLACK (normal blending), its rim flickering
    scene.Add( { 0, 0, 0 }, [ & ]() {
        _frame.FillCircle( position, horizon + std::sin( anim * 5 ) * 0.8, { 0.01, 0, 0.03 } );
        _frame.StrokeCircle( position, horizon * 1.08, { 0.85, 0.55, 1, 0.75 + std::sin( anim * 3 ) * 0.2 }, 2 );
    } );

    // the far side of the disk, lensed over and under the horizon: thin bright arcs turning with the disk
    scene.Add( { 0, 0, 40 }, [ & ]() {
        const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
        const auto shimmer{ 0.5 + 0.25 * std::sin( anim * 4 ) };
        _frame.StrokeCircle( position, horizon * 1.5, { 0.9, 0.7, 1, 0.3 + 0.2 * shimmer }, 1.2 );
        _frame.StrokeArc( position, horizon * 1.5, -Maths::PiHalf - 1.2, -Maths::PiHalf + 1.2, { 1, 0.85, 1, 0.55 + 0.3 * shimmer }, 3 );
        _frame.StrokeArc( position, horizon * 1.5, Maths::PiHalf - 0.8, Maths::PiHalf + 0.8, { 0.9, 0.6, 1, 0.3 + 0.2 * shimmer }, 2 );
    } );

    scene.Add( { 0, 0, 100 }, [ & ]() { drawDisk( true ); } );
    scene.Add( { 0, 0, 110 }, [ & ]() { drawDust( true ); } );

    // pre-collapse white flare:
    if( progress > 0.75 )
        scene.AddLast( [ & ]() {
            const auto flare{ ( progress - 0.75 ) * 4 };
            _frame.FillCircle( position, flare * 9, { 1, 0.95, 1, flare * 0.85 } );
        } );

    scene.Draw( _frame );
}


void SceneRenderer::_DrawEntities( const World & _world, const NanoVGRenderer::Frame & _frame, const Vector & _translation, const double _subTick )
{
    const auto & ship{ _world.Ship() };
    const auto & translation{ _translation };

    // the halos of the goodies and the mines (their solids come later, see _AddModels):
    for( const auto & goody : _world.Goodies() )
        if( _Visible( goody.position, goody.dynamic.radius + 10 ) )
            m_items.DrawHalo( goody, _frame, goody.position + translation );

    for( const auto & mine : _world.Mines() )
        if( _Visible( mine.position, mine.dynamic.radius * 2.6 ) )
            m_items.DrawHalo( mine, _frame, mine.position + translation );

    for( const auto & gravityMine : _world.GravityMines() )
        if( _Visible( gravityMine.position, GravityMine::pullRange * 0.6 ) )
            m_items.DrawHalo( gravityMine, _frame, gravityMine.position + translation );

    // singularity:
    if( _world.SingularityActive() && _Visible( _world.SingularityPosition(), 280 ) )
        _DrawSingularity( _world, _frame, translation );

    // decoy beacon: its glow and its double sonar pings:
    if( _world.DecoyActive() && _Visible( _world.DecoyPosition(), 60 ) ) {
        const auto position{ _world.DecoyPosition() + translation };
        m_decoyPing += 0.035;
        const auto ping{ m_decoyPing - std::floor( m_decoyPing ) };
        const auto ping2{ m_decoyPing + 0.5 - std::floor( m_decoyPing + 0.5 ) };
        const auto pulse{ ( std::sin( m_decoyPing * Maths::Pi2 ) + 1 ) * 0.5 };
        constexpr Color_d beaconColor{ 1, 0.72, 0.28 };
        _frame.GradientCircle( position, 46 + pulse * 10,
            { beaconColor.r, beaconColor.g, beaconColor.b, 0.4 + pulse * 0.2 }, { 1, 0.4, 0.1, 0 } );
        _frame.StrokeCircle( position, 12 + ping * 34, { beaconColor.r, beaconColor.g, beaconColor.b, ( 1 - ping ) * 0.7 }, 2.5 );
        _frame.StrokeCircle( position, 12 + ping2 * 34, { beaconColor.r, beaconColor.g, beaconColor.b, ( 1 - ping2 ) * 0.45 }, 2 );
    }

    // draw enemies (no target designation once the ship is gone):
    const Rocket * pTarget{ m_targeting ? _world.ClosestEnemy( ship.position ) : nullptr };
    for( const auto & enemy : _world.Enemies() ) {
        if( pTarget == &enemy.rocket ) {
            // faint designation line toward the closest enemy:
            _frame.Line( m_shipPlace, enemy.rocket.position + translation, { 0.1, 0.5, 1, 0.4 }, 0.75 );
            const auto vector{ enemy.rocket.position - ship.position };
            const auto shipLengths{ static_cast< int >( vector.Distance() / ( ship.dynamic.boundingBoxRadius * 2 ) ) };
            if( shipLengths >= 15 ) { // below that the target is close enough, no pointer needed
                // chevron pointer orbiting the ship, with the distance in ship lengths:
                constexpr Color_d accent{ 0.35, 0.65, 1 };
                const auto angle{ vector.Orientation() };
                const auto tip{ m_shipPlace + Vector::From( angle, ship.dynamic.boundingBoxRadius + 46 ) };
                const auto wingA{ m_shipPlace + Vector::From( angle + 0.35, ship.dynamic.boundingBoxRadius + 32 ) };
                const auto wingB{ m_shipPlace + Vector::From( angle - 0.35, ship.dynamic.boundingBoxRadius + 32 ) };
                _frame.Line( wingA, tip, { accent.r, accent.g, accent.b, 0.9 }, 2 );
                _frame.Line( wingB, tip, { accent.r, accent.g, accent.b, 0.9 }, 2 );
                _frame.Text( m_shipPlace + Vector::From( angle, ship.dynamic.boundingBoxRadius + 66 ), "sourceCodePro", 13,
                    std::to_string( shipLengths ), { 0.5, 0.8, 1, 0.85 }, NanoVGRenderer::Frame::eTextAlign::center );
            }
        }
        // nozzle and flames extend beyond the bounding box, keep a comfortable margin (the foreman: its bore head, and the glow of its flashing core):
        if( _Visible( enemy.rocket.position, enemy.type == Enemy::eType::warden ? Enemy::pylonOrbit * 1.5 : ( enemy.type == Enemy::eType::foreman ? enemy.rocket.dynamic.bodyRadius * 3 : enemy.rocket.dynamic.boundingBoxRadius + Enemy::coreRadius * 4 ) ) ) {
            if( enemy.type == Enemy::eType::foreman )
                _DrawForeman( enemy, _frame, translation );
            else if( enemy.type == Enemy::eType::warden )
                _DrawWarden( enemy, _frame, translation );
        }
    }

    // what is left of a boss:
    if( const auto * wreck{ _world.BossWreck() }; wreck != nullptr && _Visible( wreck->boss.rocket.position, 400 ) )
        _DrawWreck( *wreck, _frame, translation + wreck->boss.rocket.momentum * _subTick );

    // blast shockwaves: an initial flash, a thick expanding leading ring and a
    // fainter trailing echo:
    {
        const auto composition{ _frame.SetComposition( NanoVGRenderer::Frame::Composition::eType::add ) };
        for( const auto & blast : _world.Blasts() ) {
            if( !_Visible( blast.position, blast.radius ) )
                continue;
            const auto position{ blast.position + translation };
            const auto age{ std::min( ( blast.age + _subTick ) / World::Blast::maxAge, 1.0 ) };
            const auto expansion{ 1 - ( 1 - age ) * ( 1 - age ) };
            const auto ringRadius{ blast.radius * expansion };
            const auto fade{ std::pow( 1 - age, 1.2 ) };
            if( age < 0.35 ) // detonation flash filling the zone:
                _frame.GradientCircle( position, ringRadius,
                    { blast.ringColor.r, blast.ringColor.g, blast.ringColor.b, ( 0.35 - age ) * 1.5 },
                    { blast.ringColor.r, blast.ringColor.g, blast.ringColor.b, 0 } );
            _frame.StrokeCircle( position, ringRadius,
                Color_d{ blast.ringColor.r, blast.ringColor.g, blast.ringColor.b, fade * 0.8 }.Lit( 1.6 ), 1.5 + fade * 3 );
            _frame.StrokeCircle( position, ringRadius * 0.7,
                { blast.ringColor.r, blast.ringColor.g, blast.ringColor.b, fade * 0.4 }, 1.5 + fade * 2 );
        }
    }

    // glow of the turret:
    if( m_shipVisible && _world.TurretActive() )
        _frame.GradientCircle( _world.TurretPosition() - m_ship.position + m_shipPlace, 24, { 0.4, 0.7, 1, 0.35 }, { 0.2, 0.4, 1, 0 } );
}


void SceneRenderer::_AddModels( const World & _world, const Effects & _effects, MeshBatch & _meshes, const Vector & _translation, const double _subTick )
{
    const auto lights{ [ & ]( const Vector & _position, const double _extent ) {
            auto around{ m_lights.Around( _position, _extent ) };
            for( auto & light : around )
                if( ( light.position - _position ).DistanceSquared() < 4 ) // the glow it spreads around does not wash itself out
                    light.color = light.color * 0.3;
            return around;
        } };
    // what was destroyed, under everything alive:
    for( const auto & piece : _effects.Remains().Pieces() )
        if( const auto position{ piece.position + piece.momentum * _subTick + _translation }; _Visible( piece.position, piece.extent * 1.6 ) )
            _meshes.Add( piece.mesh, Wreckage::PoseOf( piece, position ), m_lights.Around( position, piece.extent ), Wreckage::PaintsOf( piece ), Wreckage::TintOf( piece ) );

    for( const auto & goody : _world.Goodies() )
        if( const auto position{ goody.position + _translation }; _Visible( goody.position, goody.dynamic.radius * 1.6 ) )
            m_items.Draw( goody, position, _meshes, lights( position, goody.dynamic.radius ) );
    for( const auto & mine : _world.Mines() )
        if( const auto position{ mine.position + _translation }; _Visible( mine.position, mine.dynamic.radius + 6 ) )
            m_items.Draw( mine, position, _meshes, lights( position, mine.dynamic.radius ) );
    for( const auto & gravityMine : _world.GravityMines() )
        if( const auto position{ gravityMine.position + _translation }; _Visible( gravityMine.position, gravityMine.dynamic.radius * 2 ) )
            m_items.Draw( gravityMine, position, _meshes, lights( position, gravityMine.dynamic.radius ) );
    if( _world.DecoyActive() && _Visible( _world.DecoyPosition(), 30 ) )
        m_items.DrawDecoy( _world.DecoyPosition() + _translation, m_decoyPing, _meshes, lights( _world.DecoyPosition() + _translation, 14 ) );

    const auto hull{ [ & ]( const Rocket & _rocket, const Hulls::eKind _kind ) {
            const auto radius{ _rocket.dynamic.boundingBoxRadius };
            if( !_Visible( _rocket.position, radius * 3 ) )
                return;
            const auto position{ _rocket.position + _rocket.momentum * _subTick + _translation };
            m_hulls.Draw( _rocket, _kind, 1, position, _meshes, lights( position, radius ) );
        } };
    for( const auto & enemy : _world.Enemies() )
        if( !enemy.IsBoss() )
            hull( enemy.rocket, Hulls::KindOf( static_cast< int >( enemy.type ) ) );
    for( const auto & missile : _world.Missiles() )
        hull( missile.rocket, Hulls::eKind::missile );
    if( !m_shipVisible )
        return;
    m_hulls.Draw( m_ship, Hulls::eKind::ship, _world.LaserBeams(), m_shipPlace, _meshes, lights( m_shipPlace, m_ship.dynamic.boundingBoxRadius ) );
    if( _world.TurretActive() ) {
        const auto position{ _world.TurretPosition() - m_ship.position + m_shipPlace }; // it goes where the ship goes
        m_items.DrawTurret( position, _world.TurretOrientation(), _meshes, lights( position, 8 ) );
    }
}


void SceneRenderer::DrawShowcase( const World & _world, Graphics & _graphics, const Vector & _center, const double _scale, const double _toFlight )
{
    // on a turntable, between two studio lights, until it turns to its heading and leaves:
    m_showcaseAngle += 0.006 * ( 1 - _toFlight );
    auto ship{ _world.Ship() };
    ship.engine.thrust = ship.engine.power * ( 0.35 + 0.65 * _toFlight );
    const auto turn{ std::remainder( ship.orientation + Maths::Pi - m_showcaseAngle, Maths::Pi2 ) };
    const auto angle{ m_showcaseAngle + turn * _toFlight };
    const auto roll{ 0.22 * std::sin( m_showcaseAngle * 2.3 ) * ( 1 - _toFlight ) - 0.45 * std::sin( _toFlight * Maths::Pi ) * ( turn > 0 ? 1 : -1 ) };
    const auto flame{ 1 + 2.2 * _toFlight * _toFlight };
    const std::vector< LightField::Light > lights{ { _center + Vector{ -260, -120 }, { 0.32, 0.42, 0.60 }, 640, 150 }, { _center + Vector{ 280, 90 }, { 0.62, 0.32, 0.15 }, 560, 70 } };
    auto & sprites{ _graphics.Sprites() };
    sprites.Light( SpriteBatch::eShape::glow, _center, { 230, 150 }, 0, { 0.10, 0.22, 0.42 }, 0.8 );
    for( const auto & nozzle : Hulls::MainNozzles( ship, Hulls::eKind::ship ) ) {
        // the nozzles are given for the real heading of the ship:
        const auto place{ _center + Vector::From( nozzle.offset.Orientation() - ship.orientation + angle + Maths::Pi, nozzle.offset.Distance() * _scale ) };
        sprites.Light( SpriteBatch::eShape::glow, place + Vector::From( angle + Maths::Pi, nozzle.radius * _scale * flame ), { nozzle.radius * _scale * 2.4 * flame, nozzle.radius * _scale * 1.1 }, angle, { 0.35, 0.6, 1 }, 0.9 );
    }
    sprites.Flush( _graphics.Screen() );
    m_hulls.DrawAt( ship, Hulls::eKind::ship, _world.LaserBeams(), MeshBatch::Pose::Flying( _center, angle, roll, _scale ), _graphics.Meshes(), lights );
    _graphics.Meshes().Flush( _graphics.Screen() );
}


void SceneRenderer::_DrawWreck( const World::Wreck & _wreck, const NanoVGRenderer::Frame & _frame, const Vector & _translation )
{
    // the boss as it was, coming apart: shaken harder and harder, flashing, everything open
    auto boss{ _wreck.boss };
    boss.boss.coreFlash = ( _wreck.age / 4 ) % 4 == 0 ? 1 : 0;
    boss.boss.vent = 2;
    boss.boss.phase = 2;
    const auto shake{ 1 + 9 * _wreck.Progress() * _wreck.Progress() };
    const Vector jolt{ std::sin( _wreck.age * 2.9 ) * shake, std::sin( _wreck.age * 3.7 + 1 ) * shake };
    if( boss.type == Enemy::eType::warden )
        _DrawWarden( boss, _frame, _translation + jolt );
    else
        _DrawForeman( boss, _frame, _translation + jolt );
}


SceneRenderer::Mood SceneRenderer::_MoodOf( const World & _world )
{
    // stage 1: deep space, cold and blue; stage 2: the glare of the planet, warm; free play: the wild belt. A boss takes the place over
    const auto & stage{ _world.Stage() };
    if( stage.Phase() == StageDirector::ePhase::freePlay )
        return { { { 0.02, 0.055, 0.075 }, { 0.03, 0.17, 0.16 }, { 0.24, 0.08, 0.27 }, { 0.80, 0.95, 1 }, 0.10, 0.20 }, { 0.02, 0.07, 0.09 }, { 0.98, 1.02, 1.02 } };
    if( const auto * boss{ _world.Boss() != nullptr ? _world.Boss() : ( _world.BossWreck() != nullptr ? &_world.BossWreck()->boss : nullptr ) } ) {
        if( boss->type == Enemy::eType::warden )
            return { { { 0.045, 0.02, 0.10 }, { 0.17, 0.07, 0.30 }, { 0.05, 0.16, 0.34 }, { 0.85, 0.80, 1 }, 0.12, 0.16 }, { 0.06, 0.03, 0.12 }, { 1, 0.98, 1.05 } };
        return { { { 0.055, 0.025, 0.03 }, { 0.26, 0.09, 0.045 }, { 0.30, 0.17, 0.05 }, { 1, 0.80, 0.62 }, 0.16, 0.22 }, { 0.09, 0.04, 0.03 }, { 1.05, 0.99, 0.94 } };
    }
    if( stage.StageNumber() >= 2 )
        return { { { 0.05, 0.035, 0.045 }, { 0.22, 0.12, 0.075 }, { 0.04, 0.18, 0.23 }, { 1, 0.86, 0.66 }, 0.30, 0.30 }, { 0.03, 0.05, 0.08 }, { 1.05, 1, 0.94 } };
    return { { { 0.018, 0.035, 0.085 }, { 0.035, 0.11, 0.22 }, { 0.20, 0.06, 0.22 }, { 0.82, 0.91, 1 }, 0.11, 0.18 }, { 0.02, 0.05, 0.10 }, { 0.98, 1, 1.04 } };
}


void SceneRenderer::_UpdateMood( const World & _world )
{
    const auto target{ _MoodOf( _world ) };
    if( !m_mood ) {
        m_mood = target;
        return;
    }
    const auto blend{ []( auto & _value, const auto & _target ) {
            if constexpr( std::is_same_v< std::remove_cvref_t< decltype( _value ) >, double > )
                _value += ( _target - _value ) * 0.012;
            else
                _value = { _value.r + ( _target.r - _value.r ) * 0.012, _value.g + ( _target.g - _value.g ) * 0.012, _value.b + ( _target.b - _value.b ) * 0.012 };
        } };
    blend( m_mood->backdrop.gasDeep, target.backdrop.gasDeep );
    blend( m_mood->backdrop.gasBody, target.backdrop.gasBody );
    blend( m_mood->backdrop.gasVeil, target.backdrop.gasVeil );
    blend( m_mood->backdrop.sun, target.backdrop.sun );
    blend( m_mood->backdrop.glare, target.backdrop.glare );
    blend( m_mood->backdrop.shafts, target.backdrop.shafts );
    blend( m_mood->shadows, target.shadows );
    blend( m_mood->highlights, target.highlights );
}


void SceneRenderer::_DrawBackground( const World & _world, Graphics & _graphics, const Vector & _travel, const Vector & _motion, const Shot & _shot, const bool _scenery )
{
    const auto closeness{ std::pow( _shot.zoom, 0.35 ) / _shot.zoom }; // the camera moves toward the ship, the sky stays far away
    m_sceneryView = { m_screen, _travel, closeness, m_screen * ( _shot.zoom * closeness ), _scenery ? std::clamp( 1 - 1.4 * _shot.speed, 0.0, 1.0 ) : 0, m_seconds, m_place, m_mood->backdrop.gasBody };
    const auto landmark{ Scenery::Planet( m_sceneryView ) };
    const Backdrop::Scene scene{ m_screen, _travel, m_seconds, closeness, m_heading, _shot.speed, landmark, m_mood->backdrop, m_lights, m_planets };
    const auto & backdrop{ _graphics.GetBackdrop() };
    backdrop.PrepareGas( scene );
    _graphics.GetPostProcess().BeginBackground();
    backdrop.DrawGas();
    m_starField.SetDensity( _world.Stage().StarDensity() );
    if( _shot.tunnel < 1 )
        m_starField.Draw( _graphics.Sprites(), _motion + m_heading * ( 700 * _shot.speed * _shot.speed ), m_seconds,
            { m_screenCenter, closeness, ( 1 + 4 * _shot.speed ) * ( 1 - _shot.tunnel ), landmark.position, landmark.presence > 0.5 ? landmark.radius * 0.985 : 0 } );
    _graphics.Sprites().Flush( m_screen );
    m_scenery.DrawFar( m_sceneryView, m_lights, _graphics.Meshes(), _graphics.Sprites() );
    backdrop.DrawPlanets( scene );
}


void SceneRenderer::DrawBackdrop( const World & _world, Graphics & _graphics, const Foreground & _foreground )
{
    m_seconds += 1.0 / 60;
    _UpdateMood( _world );
    m_planets.clear();
    m_screen = _graphics.Screen();
    m_screenCenter = m_shipPlace = m_screen * 0.5;
    m_place = _world.Stage().Progress();
    m_lights.Clear( m_screen );
    _DrawBackground( _world, _graphics, _world.Ship().position + m_journey + Vector{ m_seconds * 14, m_seconds * 5 }, _world.Ship().momentum * 2, {}, !_foreground ); // drifting slowly
    const auto & postProcess{ _graphics.GetPostProcess() };
    postProcess.BeginScene( _graphics.Screen(), {} );
    if( _foreground )
        _foreground( _graphics.CreateFrame() );
    PostProcess::Look look;
    look.screen = _graphics.Screen();
    look.seconds = m_seconds;
    look.aberration = 0.0008;
    look.shadows = m_mood->shadows;
    look.highlights = m_mood->highlights;
    postProcess.Finish( look, _graphics.Physical() );
}


void SceneRenderer::Arrive( const World & _world )
{
    m_journey += Vector::From( _world.Ship().orientation + Maths::Pi, 9000 );
    m_mood.reset();
    m_place = _world.Stage().Progress();
}


void SceneRenderer::Draw( const World & _world, const Effects & _effects, Graphics & _graphics, const Moment & _moment, const Shot & _shot )
{
    m_seconds += _moment.pace / 60;
    _UpdateMood( _world );
    _graphics.SetZoom( _shot.zoom );
    m_screen = _graphics.Screen();
    m_screenCenter = m_screen * 0.5;
    { // the flames and the alarms of the ship keep blinking from one frame to the next:
        const auto last{ m_ship };
        m_ship = _world.Ship();
        m_ship.shieldBlink = last.shieldBlink;
        m_ship.propellantBlink = last.propellantBlink;
        m_ship.engine.burster = last.engine.burster;
        m_ship.rotator.burster = last.rotator.burster;
    }
    m_ship.engine.thrust = std::max( m_ship.engine.thrust, m_ship.engine.power * _shot.thrust );
    m_shipVisible = _shot.ship && !_world.ShipDestroyed();
    m_heading = Vector::From( m_ship.orientation + Maths::Pi, 1 );
    m_targeting = m_shipVisible && _shot.zoom == 1;
    if( m_place < 0 )
        m_place = _world.Stage().Progress();
    // in slow motion the picture goes on between two ticks, everything moving along its momentum:
    m_camera = m_ship.position + m_ship.momentum * _moment.subTick + _shot.offset + m_heading * _shot.travel;
    m_shipPlace = m_screenCenter - _shot.offset;
    const Vector translation{ m_screenCenter - m_camera };
    // the camera moving by itself is seen on the stars too, unless it is a cut:
    const auto pan{ _shot.offset - m_lastOffset };
    m_lastOffset = _shot.offset;
    const auto motion{ m_ship.momentum * ( 2 * _moment.pace ) + ( pan.Distance() < 90 ? pan * 2 : Vector{} ) };
    const auto & screen{ m_screen };
    auto & sprites{ _graphics.Sprites() };
    const auto & postProcess{ _graphics.GetPostProcess() };

    if( _shot.tunnel > 0.5 ) // nothing can be told apart at this speed
        m_planets.clear();
    else
        _CollectPlanets( _world, translation );
    _GatherLights( _world, _effects, translation, _moment.subTick );
    _DrawBackground( _world, _graphics, m_camera + m_journey, motion, _shot, true );

    // the singularity bends the universe behind it, more and more:
    PostProcess::Lens lens;
    if( _world.SingularityActive() )
        lens = { _world.SingularityPosition() + translation, 34 * std::min( _world.SingularityProgress() * 8, 1.0 ) * ( 1 + 0.9 * _world.SingularityProgress() ) };
    postProcess.BeginScene( screen, lens );
    if( _shot.tunnel > 0 )
        _AddTunnel( sprites, _shot );

    _AddSmoke( _world, _effects, sprites, translation, _moment.subTick );
    for( const auto & enemy : _world.Enemies() )
        if( !enemy.IsBoss() && _Visible( enemy.rocket.position, enemy.rocket.dynamic.boundingBoxRadius + 160 ) )
            _AddPlumes( enemy.rocket, Hulls::KindOf( static_cast< int >( enemy.type ) ), sprites, translation + enemy.rocket.momentum * _moment.subTick );
    for( const auto & missile : _world.Missiles() )
        if( _Visible( missile.rocket.position, missile.rocket.dynamic.boundingBoxRadius + 120 ) )
            _AddPlumes( missile.rocket, Hulls::eKind::missile, sprites, translation + missile.rocket.momentum * _moment.subTick );
    if( m_shipVisible )
        _AddPlumes( m_ship, Hulls::eKind::ship, sprites, m_shipPlace - m_ship.position );
    sprites.Flush( screen );

    _DrawEntities( _world, _graphics.CreateFrame(), translation, _moment.subTick );
    _AddModels( _world, _effects, _graphics.Meshes(), translation, _moment.subTick );
    _graphics.Meshes().Flush( screen );
    m_items.DrawLetters( _graphics.CreateFrame() );

    if( _effects.ShieldPresence() > 0.02 && m_shipVisible )
        _graphics.GetEnergyShield().Draw( screen, m_shipPlace, 100, _world.PlasmaShieldActive() ? _world.PlasmaShieldRadius() / 100 : -1, _effects.ShieldPresence(), m_seconds, _effects.ShieldRipples( _moment.subTick ) );

    m_scenery.AddNear( m_sceneryView, sprites );
    _AddBeams( _world, _effects, sprites, translation, _moment.subTick ); // over the rocks passing in front of the lens: what is dangerous is always seen
    sprites.Flush( screen );

    postProcess.Finish( _Look( _world, _effects, translation, _moment.subTick, _shot ), _graphics.Physical() );
    _graphics.SetZoom( 1 ); // what comes on top of the picture does not move with the camera
}


void SceneRenderer::_AddTunnel( SpriteBatch & _sprites, const Shot & _shot ) const
{
    // the stars are lines, rushing past the ship: every one has its lane, its depth (the closest are the longest, the fastest and the thickest), its phase
    using eShape = SpriteBatch::eShape;
    const auto hash{ []( const double _a, const double _b ) { const auto v{ std::sin( _a * 12.9898 + _b * 78.233 ) * 43758.5453 }; return v - std::floor( v ); } };
    const Vector across{ -m_heading.v, m_heading.u };
    const auto angle{ m_heading.Orientation() };
    const auto reach{ m_screen.Distance() * 0.5 };
    constexpr int lanes{ 260 };
    for( int i{ 0 }; i < lanes; i++ ) {
        const auto depth{ hash( i, 1 ) * hash( i, 1 ) }; // mostly far ones
        const auto side{ ( hash( i, 2 ) * 2 - 1 ) * reach };
        const auto half{ 60 + 330 * depth };
        const auto length{ ( reach + half ) * 2 };
        const auto phase{ hash( i, 3 ) + m_seconds * ( 1500 + 5200 * depth ) / length };
        const auto place{ m_shipPlace + across * side + m_heading * ( length * ( 0.5 - ( phase - std::floor( phase ) ) ) ) };
        const auto hue{ hash( i, 4 ) };
        const Color_d color{ hue < 0.55 ? Color_d{ 0.42, 0.68, 1 } : ( hue < 0.85 ? Color_d{ 0.80, 0.90, 1 } : Color_d{ 0.72, 0.48, 1 } ) };
        const auto clear{ std::clamp( ( std::abs( side ) - 20 ) / 60, 0.0, 1.0 ) }; // the ship itself stays readable
        _sprites.Light( eShape::beam, place, { half, 0.9 + 2.6 * depth }, angle, color, ( 0.25 + 1.15 * depth ) * _shot.tunnel * ( 0.25 + 0.75 * clear ) );
    }
    // the light piling up in front of the ship, and its wake:
    const auto radius{ m_ship.dynamic.boundingBoxRadius };
    _sprites.Light( eShape::glow, m_shipPlace + m_heading * ( radius * 1.9 ), { radius * 1.3, radius * 3.2 }, angle, { 0.45, 0.72, 1 }, 0.9 * _shot.tunnel );
    for( const auto side : { -1.0, 1.0 } )
        _sprites.Light( eShape::beam, m_shipPlace + m_heading * ( radius * 0.2 ) + across * ( side * radius * 2.1 ), { radius * 3.2, 3.5 }, angle - side * 0.42, { 0.45, 0.72, 1 }, 1.1 * _shot.tunnel );
    _sprites.Light( eShape::beam, m_shipPlace - m_heading * ( reach * 0.55 ), { reach * 0.6, radius * 0.9 }, angle, { 0.32, 0.55, 1 }, 0.8 * _shot.tunnel );
}


void SceneRenderer::_CollectPlanets( const World & _world, const Vector & _translation )
{
    // the attractors whose body or pull reaches the screen; the grid query only visits the cells around the view instead of the whole field:
    m_planets.clear();
    const auto & ship{ _world.Ship() };
    const auto & attractors{ _world.Attractors() };
    attractors.ForEachInRect( m_camera - m_screenCenter, m_camera + m_screenCenter, attractors.MaxRadius() * haloRadiusFactor,
        [ & ]( const int, const Attractor & _attractor ){
            if( !_Visible( _attractor.position, _attractor.radius * haloRadiusFactor ) )
                return;
            // its atmosphere lights up as it takes hold of the ship:
            const auto distance{ ( _attractor.position - ship.position ).Distance() };
            const double maxDistance{ AttractorField::distanceThreshold * _attractor.mass * ship.dynamic.totalMass };
            const auto pull{ distance < maxDistance ? 1 - std::pow( distance / maxDistance, 2 ) : 0 };
            const auto seed{ std::sin( _attractor.position.u * 0.0129 + _attractor.position.v * 0.0782 ) * 437.58 };
            m_planets.emplace_back( Backdrop::Planet{ _attractor.position + _translation, _attractor.radius, std::pow( pull, 1.5 ),
                std::clamp( 1 - _attractor.shield / ( 10 * _attractor.mass ), 0.0, 1.0 ), seed - std::floor( seed ) } );
        } );
}


void SceneRenderer::_GatherLights( const World & _world, const Effects & _effects, const Vector & _translation, const double _subTick )
{
    m_lights.Clear( m_screen );
    for( const auto & planet : m_planets )
        m_lights.AddOccluder( planet.position, planet.radius );

    // what explodes:
    for( const auto & flash : _effects.Flashes() ) {
        const auto t{ std::min( ( flash.age + _subTick ) / flash.life, 1.0 ) };
        m_lights.Add( flash.position + _translation, flash.color, flash.intensity * ( 1 - t ) * ( 1 - t ), flash.radius, flash.intensity < 1 ? 70 : 0, 90 );
    }
    // what shoots:
    for( const auto & laser : _world.Lasers() )
        if( _Visible( laser.position, 200 ) ) {
            const auto life{ 1 - static_cast< double >( laser.lifeSpan ) / Laser::maxLifeSpan };
            m_lights.Add( laser.position + laser.momentum * ( 0.5 + _subTick ) + _translation, { 0.45, 1, 0.35 }, 0.55 * life, 190, 110 );
        }
    for( const auto & slug : _world.Slugs() )
        m_lights.Add( slug.position + slug.momentum * _subTick + _translation, { 1, 0.45, 0.15 }, 1.1, 230, 40 );
    // what flies:
    const auto engine{ [ & ]( const Rocket & _rocket, const Color_d & _color, const double _intensity, const double _radius ) {
            const auto ratio{ std::clamp( _rocket.engine.thrust / _rocket.engine.power, 0.0, 1.0 ) };
            m_lights.Add( _rocket.position + _rocket.momentum * _subTick + _translation + Vector::From( _rocket.orientation, _rocket.dynamic.boundingBoxRadius + 12 ), _color, _intensity * ratio, _radius, 30, 40 );
        } };
    for( const auto & missile : _world.Missiles() )
        if( missile.lifeSpan == 0 )
            engine( missile.rocket, missile.targetShip ? Color_d{ 1, 0.35, 0.25 } : Color_d{ 0.4, 0.65, 1 }, 0.6, 170 );
    for( const auto & enemy : _world.Enemies() ) {
        const auto position{ enemy.rocket.position + _translation };
        if( enemy.type == Enemy::eType::warden ) {
            const auto exposed{ enemy.PylonsAlive() == 0 };
            m_lights.Add( position, exposed ? Color_d{ 1, 0.4, 0.7 } : Color_d{ 0.6, 0.4, 1 }, exposed ? 1.7 : 0.8, 620, 0, 260 );
            for( int i{ 0 }; i < Enemy::pylonCount; i++ )
                if( enemy.PylonAlive( i ) )
                    m_lights.Add( enemy.PylonPosition( i ) + _translation, { 0.5, 0.75, 1 }, enemy.boss.pylonFlash.at( static_cast< size_t >( i ) ) > 0 ? 1.8 : 0.8, 300, 0, 90 );
        }
        else if( enemy.type == Enemy::eType::foreman ) {
            const auto open{ enemy.boss.vent == 2 }, warning{ enemy.boss.vent == 1 };
            m_lights.Add( enemy.CorePosition() + _translation, open ? Color_d{ 0.3, 0.9, 1 } : Color_d{ 1, 0.55, 0.15 }, open ? 2.2 : ( warning ? 1.3 : 0.25 ), open ? 620 : 420, 0, 60 );
            m_lights.Add( position, { 1, 0.45, 0.12 }, 0.16 + 0.22 * enemy.boss.phase, 420, 0, 200 );
        }
        else
            engine( enemy.rocket, { 1, 0.5, 0.3 }, 0.8, 220 );
    }
    if( const auto * wreck{ _world.BossWreck() } )
        m_lights.Add( wreck->boss.rocket.position + _translation, wreck->boss.type == Enemy::eType::warden ? Color_d{ 0.75, 0.5, 1 } : Color_d{ 1, 0.55, 0.2 },
            ( 0.9 + 2.0 * wreck->Progress() ) * ( 0.8 + 0.2 * std::sin( wreck->age * 1.9 ) ), 700 + 500 * wreck->Progress(), 0, 240 );
    // what waits:
    for( const auto & mine : _world.Mines() )
        m_lights.Add( mine.position + _translation, { 0.25, 1, 0.5 }, 0.40, 130 );
    for( const auto & gravityMine : _world.GravityMines() )
        m_lights.Add( gravityMine.position + _translation, { 1, 0.15, 0.3 }, 0.55 + 0.2 * std::sin( gravityMine.grow ), 190 );
    for( const auto & goody : _world.Goodies() )
        m_lights.Add( goody.position + _translation, { 0.6, 0.8, 1 }, 0.45, 150 );
    if( _world.DecoyActive() )
        m_lights.Add( _world.DecoyPosition() + _translation, { 1, 0.7, 0.3 }, 1.1, 260 );
    if( _world.SingularityActive() )
        m_lights.Add( _world.SingularityPosition() + _translation, { 0.6, 0.35, 1 }, 1.2 + 2 * _world.SingularityProgress(), 640 );
    // and the ship, carrying its own light:
    if( m_shipVisible ) {
        const auto & ship{ m_ship };
        m_lights.Add( m_shipPlace, { 0.55, 0.75, 1 }, 0.42, 330, 0, 110 );
        const auto ratio{ std::clamp( ship.engine.thrust / ship.engine.power, 0.0, 1.0 ) };
        m_lights.Add( m_shipPlace + Vector::From( ship.orientation, ship.dynamic.boundingBoxRadius + 14 ), { 1, 0.62, 0.35 }, 1.1 * ratio, 300, 0, 40 );
        m_lights.Add( m_shipPlace, { 0.25, 1, 0.6 }, 0.75 * _effects.ShieldPresence() * ( 0.6 + 0.4 * _world.PlasmaShieldRamp() ), 360, 0, 140 );
        if( _world.TurretActive() )
            m_lights.Add( _world.TurretPosition() - ship.position + m_shipPlace, { 0.4, 0.7, 1 }, 0.5, 150 );
    }
    m_lights.Select();
}


void SceneRenderer::_AddSmoke( const World & _world, const Effects & _effects, SpriteBatch & _sprites, const Vector & _translation, const double _subTick )
{
    using eKind = Effects::Particle::eKind;
    using eShape = SpriteBatch::eShape;
    for( const auto & particle : _effects.Particles() ) {
        if( particle.kind == eKind::spark || particle.kind == eKind::flare ) // above everything, later
            continue;
        const auto t{ std::min( ( particle.age + _subTick ) / particle.life, 1.0 ) };
        const auto extent{ particle.size * 3.5 };
        if( !_Visible( particle.position, extent ) )
            continue;
        const auto position{ particle.position + particle.momentum * _subTick + _translation };
        const auto angle{ particle.angle + particle.spin * _subTick };
        if( particle.kind == eKind::ember ) {
            _sprites.Light( eShape::glow, position, { particle.size * 2.4, particle.size * 2.4 }, 0, particle.color, particle.heat * ( 1 - t ) * ( 0.6 + 0.4 * std::sin( particle.age * 0.6 + particle.seed * 50 ) ) );
            continue;
        }
        const auto received{ m_lights.At( position ) };
        const auto glow{ particle.heat * std::exp( -t * ( particle.kind == eKind::smoke ? 6.5 : 5.0 ) ) };
        const auto & sun{ m_mood->backdrop.sun };
        const auto lit{ [ & ]( const double _albedo, const double _sun ) {
                const auto channel{ [ & ]( const double _color, const double _fromSun, const double _received ) {
                        return _albedo * ( _fromSun * _sun + std::min( _received, 1.6 ) ) + std::pow( _color, 0.8 + 3.2 * t ) * glow; // its color deepens as it cools down
                    } };
                return Color_d{ channel( particle.color.r, sun.r, received.r ), channel( particle.color.g, sun.g, received.g ), channel( particle.color.b, sun.b, received.b ) };
            } };
        if( particle.kind == eKind::smoke ) {
            const auto size{ particle.size * ( 1 + 2.1 * std::sqrt( t ) ) };
            auto color{ lit( 0.55, 0.16 ) };
            color.a = 0.42 * std::min( t * 9 + 0.25, 1.0 ) * ( 1 - t );
            _sprites.Add( { eShape::smoke, position, { size, size }, angle, color, particle.seed } );
        }
        else {
            auto color{ lit( 0.22, 0.25 + 0.9 * std::pow( std::abs( std::sin( angle * 1.7 + particle.seed * 9 ) ), 3 ) ) }; // catching the sun as it tumbles
            color.a = std::min( ( 1 - t ) * 4, 1.0 );
            _sprites.Add( { eShape::shard, position, { particle.size * 1.3, particle.size * 0.9 }, angle, color, particle.seed } );
        }
    }

    // the dust of the simulation: exhausts, wind, impacts
    for( const auto & particule : _world.Particules() )
        if( _Visible( particule.position, 12 ) ) {
            const auto speed{ particule.momentum.Distance() };
            const auto size{ particule.width * 1.05 + 0.5 };
            _sprites.Light( eShape::glow, particule.position + particule.momentum * _subTick + _translation, { size + speed * 0.8, size }, speed > 0 ? particule.momentum.Orientation() : 0, particule.GetColor(), 1.5 );
        }
}


void SceneRenderer::_AddPlumes( const Rocket & _rocket, const Hulls::eKind _kind, SpriteBatch & _sprites, const Vector & _translation ) const
{
    using eShape = SpriteBatch::eShape;
    const auto center{ _rocket.position + _translation };
    const Color_d fire{ 0.75 + 0.25 * _rocket.color.r, 0.34 + 0.22 * _rocket.color.g, 0.06 + 0.22 * _rocket.color.b };
    if( _rocket.engine.thrust > 0 ) {
        const auto ratio{ std::min( _rocket.engine.thrust / _rocket.engine.power, 1.0 ) };
        // beating quickly while it burns, slower while it dies out:
        const auto beat{ ( _rocket.engine.burster++ % ( _rocket.engine.burst ? 2 : 4 ) == 0 ? 1.12 : 0.93 ) + Maths::Random( -0.05, 0.05 ) };
        for( const auto & nozzle : Hulls::MainNozzles( _rocket, _kind ) ) {
            const auto width{ nozzle.radius * 1.65 };
            const auto length{ width * ( 2.2 + 5 * ratio ) * beat };
            const auto along{ [ & ]( const double _distance ) { return center + nozzle.offset + Vector::From( _rocket.orientation, _distance ); } };
            _sprites.Light( eShape::glow, along( length * 0.1 ), { width * 3, width * 3 }, 0, fire, 0.4 * ratio );
            _sprites.Light( eShape::glow, along( length * 0.5 ), { length * 0.85, width * 1.05 }, _rocket.orientation, fire, 1.7 * ratio );
            _sprites.Light( eShape::glow, along( length * 0.24 ), { length * 0.46, width * 0.62 }, _rocket.orientation, { 0.7, 0.85, 1 }, 2.8 * ratio );
            for( int i{ 0 }; i < 3; i++ ) // shock diamonds
                _sprites.Light( eShape::glow, along( length * ( 0.22 + 0.2 * i ) ), { width * ( 0.4 - i * 0.08 ), width * ( 0.34 - i * 0.07 ) }, _rocket.orientation, { 1, 0.95, 0.85 }, ( 2.6 - i * 0.7 ) * ratio );
        }
    }
    for( const auto pair : { Rocket::Rotator::left, Rocket::Rotator::right } ) {
        const auto thrust{ _rocket.rotator.thrust.at( static_cast< size_t >( pair ) ) };
        if( thrust <= 0 )
            continue;
        const auto ratio{ std::min( thrust / _rocket.rotator.power, 1.0 ) };
        const auto beat{ _rocket.rotator.burster.at( static_cast< size_t >( pair ) )++ % ( _rocket.rotator.burst.at( static_cast< size_t >( pair ) ) ? 2 : 4 ) == 0 ? 1.2 : 0.85 };
        for( const auto & burst : _rocket.dynamic.rotators.at( static_cast< size_t >( pair ) ) ) {
            const auto length{ ( 5 + 9 * ratio ) * beat };
            _sprites.Light( eShape::glow, center + burst.position + Vector::From( burst.orientation, length * 0.5 ), { length, 3.6 }, burst.orientation, fire, 1.7 * ratio );
            _sprites.Light( eShape::glow, center + burst.position + Vector::From( burst.orientation, length * 0.2 ), { length * 0.5, 2.4 }, burst.orientation, { 0.8, 0.9, 1 }, 2.2 * ratio );
        }
    }
}


void SceneRenderer::_AddBeams( const World & _world, const Effects & _effects, SpriteBatch & _sprites, const Vector & _translation, const double _subTick )
{
    using eShape = SpriteBatch::eShape;
    for( const auto & laser : _world.Lasers() )
        if( _Visible( laser.position, 80 ) ) {
            const auto life{ static_cast< double >( laser.lifeSpan ) / Laser::maxLifeSpan };
            const auto color{ Color_d::FadeRadium( life ) };
            _sprites.Light( eShape::beam, laser.dynamic.positionA + laser.momentum * ( 0.5 + _subTick ) + _translation, { laser.momentum.Distance() * 0.62, 6.5 }, laser.momentum.Orientation(), color, 2.4 - life );
        }

    // the sniper slugs: long hot tracers with a white-hot head, unmissable
    for( const auto & slug : _world.Slugs() )
        if( _Visible( slug.position, 60 ) ) {
            const auto head{ slug.position + slug.momentum * _subTick + _translation };
            const auto speed{ slug.momentum.Distance() };
            _sprites.Light( eShape::beam, head - slug.momentum * 1.6, { speed * 2.3, 7 }, slug.momentum.Orientation(), { 1, 0.36, 0.1 }, 2.8 );
            _sprites.Light( eShape::glow, head, { 22, 22 }, 0, { 1, 0.5, 0.2 }, 1.3 );
            _sprites.Light( eShape::glow, head, { 6, 6 }, 0, { 1, 0.92, 0.75 }, 4 );
        }

    for( const auto & particle : _effects.Particles() ) {
        const auto t{ std::min( ( particle.age + _subTick ) / particle.life, 1.0 ) };
        const auto position{ particle.position + particle.momentum * _subTick + _translation };
        if( particle.kind == Effects::Particle::eKind::spark && _Visible( particle.position, 30 ) ) {
            const auto white{ 0.65 * ( 1 - t ) * ( 1 - t ) };
            const Color_d color{ particle.color.r + ( 1 - particle.color.r ) * white, particle.color.g + ( 1 - particle.color.g ) * white, particle.color.b + ( 1 - particle.color.b ) * white };
            const auto speed{ particle.momentum.Distance() };
            _sprites.Light( eShape::beam, position, { particle.size * 1.6 + speed * 1.15, particle.size * 1.7 }, speed > 0.01 ? particle.momentum.Orientation() : 0, color, particle.heat * ( 1 - t ) * ( 1 - t ) );
        }
        else if( particle.kind == Effects::Particle::eKind::flare && _Visible( particle.position, particle.size * 2 ) ) {
            const auto size{ particle.size * ( 0.8 + 0.7 * t ) };
            _sprites.Light( eShape::flare, position, { size * 1.7, size }, 0, particle.color, particle.heat * ( 1 - t ) * ( 1 - t ) );
        }
    }
}


PostProcess::Look SceneRenderer::_Look( const World & _world, const Effects & _effects, const Vector & _translation, const double _subTick, const Shot & _shot ) const
{
    PostProcess::Look look;
    look.screen = m_screen;
    look.seconds = m_seconds;
    look.shadows = m_mood->shadows;
    look.highlights = m_mood->highlights;
    _effects.Direct( look );
    look.shake = ( look.shake + Vector{ std::sin( m_seconds * 97 ) + 0.5 * std::sin( m_seconds * 61 ), std::sin( m_seconds * 113 + 1 ) } * _shot.tremor ) * ( 1 / _shot.zoom );
    look.aberration += 0.010 * _shot.speed * _shot.speed;
    look.exposure *= 1 + 5 * _shot.flash; // a glare rather than a veil
    if( _shot.flash * 0.45 > look.flash.a )
        look.flash = { 0.80, 0.90, 1, _shot.flash * 0.45 };

    // the strongest shockwaves first, there may be more than the shader takes:
    for( const auto & wave : _effects.Waves() ) {
        const auto t{ ( wave.age + _subTick ) / wave.life };
        if( t <= 0 || t >= 1 || !_Visible( wave.position, wave.reach ) )
            continue;
        look.shockwaves.emplace_back( PostProcess::Shockwave{ wave.position + _translation, wave.reach * ( 1 - ( 1 - t ) * ( 1 - t ) ), 22 + wave.reach * 0.17, wave.strength * ( 1 - t ) * ( 1 - t ) } );
    }
    std::ranges::sort( look.shockwaves, []( const auto & _a, const auto & _b ) { return _a.strength > _b.strength; } );

    // the hot air behind the engines:
    const auto heat{ [ & ]( const Rocket & _rocket, const Hulls::eKind _kind, const Vector & _center ) {
            const auto ratio{ std::clamp( _rocket.engine.thrust / _rocket.engine.power, 0.0, 1.0 ) };
            if( ratio > 0.15 )
                look.heats.emplace_back( PostProcess::Heat{ _center + Hulls::MainNozzles( _rocket, _kind ).front().offset, _rocket.orientation, 60 + 130 * ratio, 9 * ratio } );
        } };
    if( m_shipVisible )
        heat( m_ship, Hulls::eKind::ship, m_shipPlace );
    for( const auto & enemy : _world.Enemies() )
        if( !enemy.IsBoss() && _Visible( enemy.rocket.position, 100 ) )
            heat( enemy.rocket, Hulls::KindOf( static_cast< int >( enemy.type ) ), enemy.rocket.position + _translation );
    return look;
}

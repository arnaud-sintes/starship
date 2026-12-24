#include "Staging.h"


namespace
{
    constexpr double launchSeconds{ 1.0 }, chargeSeconds{ 0.7 }, longChargeSeconds{ 1.0 }, tunnelSeconds{ 0.95 };
    constexpr double jumpSpeed{ 12000 };    // units per second, for the eye only
    constexpr double arrivalZoom{ 1.7 }, settleSeconds{ 2.2 };
    constexpr double entranceSeconds{ 2.9 };

    double Smooth( const double _t ) // [ 0, 1 ] -> [ 0, 1 ], still at both ends
    {
        const auto t{ std::clamp( _t, 0.0, 1.0 ) };
        return t * t * ( 3 - 2 * t );
    }
}


void Staging::Cut( const World & _world )
{
    *this = {};
    if( _world.Stage().Phase() == StageDirector::ePhase::intro )
        Arrive();
}


void Staging::Depart( const bool _fromHangar )
{
    m_act = eAct::jump;
    m_fromHangar = _fromHangar;
    m_clock = m_progress = m_launch = 0;
    m_startZoom = m_shot.zoom;
    m_shot.travel = 0;
    m_over = false;
}


void Staging::Arrive()
{
    Resume();
    m_zoom = arrivalZoom;
    m_settling = 0;
    m_shot = { .zoom = m_zoom };
}


void Staging::Reveal()
{
    m_act = eAct::entrance;
    m_clock = m_title = 0;
    m_over = false;
}


void Staging::Skip()
{
    m_over = true;
}


void Staging::Resume()
{
    m_act = eAct::fight;
    m_clock = m_title = m_launch = 0;
    m_killClock = m_settling = -1;
    m_zoom = 1;
    m_offset = {};
    m_shot = {};
}


void Staging::Watch( const World & _world )
{
    // the kill that ends a mission:
    const auto cleared{ _world.Stage().Phase() == StageDirector::ePhase::cleared };
    if( cleared && !m_cleared && !_world.Stage().IsBoss() )
        for( const auto & loss : _world.Losses() )
            if( loss.kind == World::Loss::eKind::enemy && !loss.wiped ) {
                m_killClock = 0;
                m_killPosition = loss.rocket.position;
                break;
            }
    m_cleared = cleared;
}


double Staging::Advance( const World & _world, const double _seconds, const bool _playing )
{
    const auto seconds{ std::min( _seconds, 0.05 ) }; // a late frame skips nothing
    m_clock += seconds;
    switch( m_act ) {
        case eAct::jump:
            _Jump( seconds );
            return 1;
        case eAct::entrance:
            _Entrance( _world );
            return 1;
        case eAct::fight:
        default:
            return _Fight( _world, seconds, _playing );
    }
}


void Staging::_Jump( const double _seconds )
{
    const auto launch{ m_fromHangar ? launchSeconds : 0 }, charge{ m_fromHangar ? chargeSeconds : longChargeSeconds };
    const auto total{ launch + charge + tunnelSeconds };
    const auto travel{ m_shot.travel };
    m_shot = {};
    m_progress = std::min( m_clock / total, 1.0 );
    m_over = m_over || m_clock >= total;
    if( m_clock < launch ) { // the ship turns to its heading, the hangar fades away
        m_launch = Smooth( m_clock / launch );
        m_shot.ship = false;
        m_shot.zoom = m_startZoom + ( jumpZoom - m_startZoom ) * m_launch;
        return;
    }
    m_launch = 1;
    if( m_clock < launch + charge ) { // the engine is pushed, the stars begin to stretch
        const auto k{ ( m_clock - launch ) / charge };
        m_shot.zoom = m_fromHangar ? jumpZoom : m_startZoom + ( jumpZoom - m_startZoom ) * Smooth( k * 1.15 );
        m_shot.thrust = Smooth( k * 1.8 );
        m_shot.speed = k * k * k;
        m_shot.tremor = 3 * k;
        m_shot.flash = 0.40 * std::pow( k, 14 );
    }
    else {
        const auto t{ m_clock - launch - charge }, left{ tunnelSeconds - t };
        m_shot.zoom = jumpZoom - 0.35 * Smooth( t / tunnelSeconds );
        m_shot.thrust = m_shot.speed = 1;
        m_shot.tunnel = Smooth( t / 0.14 );
        m_shot.tremor = 2.4;
        m_shot.flash = std::max( 0.40 * std::exp( -t * 10 ), 0.45 * std::clamp( 1 - left / 0.10, 0.0, 1.0 ) );
    }
    m_shot.travel = travel + m_shot.speed * m_shot.speed * jumpSpeed * _seconds;
}


void Staging::_Entrance( const World & _world )
{
    m_over = m_over || m_clock >= entranceSeconds || _world.Boss() == nullptr;
    if( _world.Boss() == nullptr )
        return;
    const auto & boss{ *_world.Boss() };
    const auto there{ Smooth( m_clock / 0.8 ) * ( 1 - Smooth( ( m_clock - entranceSeconds + 0.7 ) / 0.7 ) ) };
    m_shot = {};
    m_shot.offset = ( boss.rocket.position - _world.Ship().position ) * there;
    m_shot.zoom = 1 + ( boss.type == Enemy::eType::warden ? 0.22 : 0.45 ) * there + 0.03 * there * m_clock;
    m_title = Smooth( ( m_clock - 0.55 ) / 0.35 ) * ( 1 - Smooth( ( m_clock - entranceSeconds + 0.75 ) / 0.35 ) );
}


double Staging::_Fight( const World & _world, const double _seconds, const bool _playing )
{
    const auto phase{ _world.Stage().Phase() };
    const auto & ship{ _world.Ship() };
    const auto * wreck{ _world.BossWreck() };
    double pace{ 1 };

    // the slow motions: time almost stops, then picks up its pace
    if( wreck == nullptr )
        m_wreckClock = 0;
    else if( _playing ) {
        m_wreckClock += _seconds;
        pace = 0.28 + 0.72 * Smooth( ( m_wreckClock - 0.7 ) / 0.9 );
    }
    if( m_killClock >= 0 && _playing ) {
        m_killClock += _seconds;
        pace = std::min( pace, 0.25 + 0.75 * Smooth( ( m_killClock - 0.45 ) / 0.8 ) );
    }

    if( m_settling >= 0 ) { // pulling back after an arrival
        if( _playing )
            m_settling += _seconds;
        m_zoom = 1 + ( arrivalZoom - 1 ) * ( 1 - Smooth( m_settling / settleSeconds ) );
        if( m_settling >= settleSeconds )
            m_settling = -1;
    }
    else {
        // where the camera wants to be: at rest, unless there is nothing left to fight
        double zoom{ 1 }, rate{ 3.5 };
        Vector focus;
        const auto lookAt{ [ & ]( const Vector & _position ) { // between the ship, still on the picture, and what happens there
                const auto path{ _position - ship.position };
                if( path.Distance() > 900 )
                    return;
                const Vector limit{ 800 / zoom - 110, 450 / zoom - 90 };
                focus = { std::clamp( path.u * 0.6, -limit.u, limit.u ), std::clamp( path.v * 0.6, -limit.v, limit.v ) };
            } };
        if( _world.ShipDestroyed() ) {
            zoom = 1.4;
            rate = 0.7;
        }
        else if( wreck != nullptr ) {
            zoom = 1.3;
            rate = 2.2;
            lookAt( wreck->boss.rocket.position );
        }
        else if( phase == StageDirector::ePhase::cleared ) {
            const auto watching{ m_killClock >= 0 && m_killClock < 1.7 };
            zoom = watching ? 1.65 : 1.3;
            rate = watching ? 5.0 : 1.8;
            if( watching )
                lookAt( m_killPosition );
        }
        const auto step{ 1 - std::exp( -rate * _seconds ) };
        m_zoom += ( zoom - m_zoom ) * step;
        m_offset += ( focus - m_offset ) * step;
        if( zoom == 1 && std::abs( m_zoom - 1 ) < 0.002 && m_offset.DistanceSquared() < 0.1 ) {
            m_zoom = 1;
            m_offset = {};
        }
    }
    m_shot = { .zoom = m_zoom, .offset = m_offset };
    return pace;
}

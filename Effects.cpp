#include "Effects.h"


namespace
{
    constexpr size_t maxParticles{ 5000 }, maxSmoke{ 700 };
    constexpr int particlesPerTick{ 420 }; // chains of explosions degrade gracefully
    constexpr double whiteOutRadius{ 600 }; // a blast this large only comes from a dying boss

    Color_d Hue( const eFadeColor _color ) { return Color_d::FadeColor( _color, 0.62 ); } // saturated, between the white and the red ends

    Color_d Warmer( const Color_d & _color, const double _white ) // toward white
    {
        return { _color.r + ( 1 - _color.r ) * _white, _color.g + ( 1 - _color.g ) * _white, _color.b + ( 1 - _color.b ) * _white };
    }
}


Effects::Effects( const Dimension_ui & _screenDimension )
    : m_reach{ static_cast< double >( std::max( _screenDimension.width, _screenDimension.height ) ) * 0.8 }
{}


void Effects::Reset()
{
    m_particles.clear();
    m_wreckage.Clear();
    m_lostPlates.clear();
    m_flashes.clear();
    m_waves.clear();
    m_ripples.clear();
    m_smokeCount = 0;
    m_shipShield = -1;
    m_shieldPresence = 0;
    m_bossId = 0;
    m_trauma = m_punch = m_split = m_whiteOut = m_danger = m_drain = 0;
    m_barsTicks = 0;
}


void Effects::_Add( const Particle & _particle )
{
    if( m_budget <= 0 || m_particles.size() >= maxParticles )
        return;
    if( _particle.kind == Particle::eKind::smoke ) {
        if( m_smokeCount >= maxSmoke )
            return;
        m_smokeCount++;
    }
    m_budget--;
    m_particles.emplace_back( _particle );
}


void Effects::_Smoke( const Vector & _position, const Vector & _momentum, const double _size, const double _life, const double _heat, const Color_d & _color )
{
    _Add( { .kind = Particle::eKind::smoke, .position = _position, .momentum = _momentum, .drag = 0.95, .life = _life, .size = _size, .heat = _heat,
        .angle = Maths::Random( 0, Maths::Pi2 ), .spin = Maths::Random( -0.02, 0.02 ), .seed = Maths::Random( 0, 1 ), .color = _color } );
}


void Effects::_Shake( const double _strength, const Vector & _position )
{
    const auto distance{ ( _position - m_shipPosition ).Distance() };
    const auto closeness{ std::clamp( 1.15 - distance / m_reach, 0.0, 1.0 ) };
    m_trauma = std::min( m_trauma + _strength * closeness * closeness, 1.0 );
}


void Effects::_Explode( const World::Explosion & _explosion )
{
    if( ( _explosion.position - m_shipPosition ).DistanceSquared() > m_reach * m_reach )
        return;
    const auto color{ Hue( _explosion.color ) };
    const auto size{ _explosion.size }; // 0.2 (an impact), 1, 2 (a ship)
    const auto count{ [ & ]( const double _perUnit ) { return static_cast< int >( _perUnit * size + Maths::Random( 0, 1 ) ); } };

    for( int i{ count( 12 ) }; i > 0; i-- ) {
        const auto speed{ Maths::Random( 1.5, 7 + 3.5 * size ) };
        _Add( { .kind = Particle::eKind::spark, .position = _explosion.position, .momentum = _explosion.direction + Vector::From( Maths::Random( 0, Maths::Pi2 ), speed ), .drag = Maths::Random( 0.90, 0.955 ),
            .life = Maths::Random( 14, 26 + 12 * size ), .size = Maths::Random( 0.7, 1.3 + 0.3 * size ), .heat = Maths::Random( 2, 4.5 ), .color = color } );
    }
    for( int i{ count( size < 0.5 ? 0 : 5 ) }; i > 0; i-- )
        _Add( { .kind = Particle::eKind::ember, .position = _explosion.position, .momentum = _explosion.direction * 0.6 + Vector::From( Maths::Random( 0, Maths::Pi2 ), Maths::Random( 0.3, 2.4 ) ), .drag = 0.975,
            .life = Maths::Random( 45, 110 ), .size = Maths::Random( 0.8, 1.7 ), .heat = Maths::Random( 1, 2.4 ), .seed = Maths::Random( 0, 1 ), .color = color } );
    for( int i{ count( size < 0.5 ? 0 : 2.2 ) }; i > 0; i-- )
        _Smoke( _explosion.position + Vector::From( Maths::Random( 0, Maths::Pi2 ), Maths::Random( 0, 10 * size ) ), _explosion.direction * 0.5 + Vector::From( Maths::Random( 0, Maths::Pi2 ), Maths::Random( 0.2, 1.6 ) ),
            Maths::Random( 12, 20 + 10 * size ), Maths::Random( 34, 70 ), 1.5, color );
    if( m_flashes.size() < 120 )
        m_flashes.emplace_back( Flash{ _explosion.position, Warmer( color, 0.25 ), size < 0.5 ? 0.9 : 1.2 + 0.5 * size, 130 + 150 * size, 0, 6 + 8 * size } );
}


void Effects::_Blast( const World::Blast & _blast )
{
    const auto distance{ ( _blast.position - m_shipPosition ).Distance() };
    if( distance > m_reach + _blast.radius )
        return;
    const auto scale{ _blast.radius / 120 }; // 1: an enemy ship
    const auto color{ Warmer( _blast.ringColor, 0.1 ) };

    m_waves.emplace_back( Wave{ _blast.position, _blast.radius * 1.9, std::min( 9 + 13 * scale, 58.0 ), 0, 20 + 7 * scale } );
    m_flashes.emplace_back( Flash{ _blast.position, Warmer( color, 0.35 ), std::min( 1.8 + 0.6 * scale, 3.4 ), std::min( 260 + 260 * scale, 1300.0 ), 0, 14 + 7 * scale } );
    _Add( { .kind = Particle::eKind::flare, .position = _blast.position, .life = 9 + 3 * scale, .size = 70 + 75 * scale, .heat = 3.2, .color = color } );

    // the fireball, turning into smoke:
    for( int i{ static_cast< int >( 5 + 5 * std::min( scale, 4.0 ) ) }; i > 0; i-- ) {
        const auto angle{ Maths::Random( 0, Maths::Pi2 ) };
        const auto spread{ Maths::Random( 0, 1 ) };
        _Smoke( _blast.position + Vector::From( angle, spread * _blast.radius * 0.28 ), Vector::From( angle, ( 0.5 + spread * 2.4 ) * std::sqrt( scale ) ),
            Maths::Random( 18, 32 ) * std::min( std::sqrt( scale ), 2.4 ), Maths::Random( 45, 95 ), 2.1, color );
    }
    // and the splinters (the large parts: see _BreakApart):
    for( int i{ static_cast< int >( 4 * std::min( scale, 5.0 ) ) }; i > 0; i-- )
        _Add( { .kind = Particle::eKind::debris, .position = _blast.position + Vector::From( Maths::Random( 0, Maths::Pi2 ), Maths::Random( 0, _blast.radius * 0.3 ) ), .momentum = Vector::From( Maths::Random( 0, Maths::Pi2 ), Maths::Random( 0.8, 5 ) * std::sqrt( scale ) ), .drag = 0.985,
            .life = Maths::Random( 60, 150 ), .size = Maths::Random( 1.6, 4.6 ), .heat = 0.7, .angle = Maths::Random( 0, Maths::Pi2 ), .spin = Maths::Random( -0.25, 0.25 ), .seed = Maths::Random( 0, 1 ), .color = color } );

    _Shake( std::min( 0.16 + 0.2 * scale, 0.75 ), _blast.position );
    if( distance < 700 )
        m_punch = std::min( m_punch + 0.006 * scale, 0.035 );
    if( _blast.radius >= whiteOutRadius ) { // the end of a boss
        m_whiteOut = 1;
        m_trauma = 1;
        m_split = 0.03;
        m_punch = 0.06;
        for( int i{ 0 }; i < 3; i++ ) // echoes
            m_waves.emplace_back( Wave{ _blast.position, _blast.radius * ( 1.2 + i * 0.5 ), 40.0 - i * 10, -8.0 * ( i + 1 ), 50 + i * 14.0 } );
    }
}


void Effects::_BreakApart( const World & _world )
{
    const auto near{ [ & ]( const Rocket & _rocket ) { return ( _rocket.position - m_shipPosition ).DistanceSquared() < m_reach * m_reach; } };
    for( const auto & loss : _world.Losses() ) {
        const auto known{ m_lostPlates.find( loss.rocket.id ) };
        if( near( loss.rocket ) )
            m_wreckage.Break( loss, loss.kind != World::Loss::eKind::ship && known != m_lostPlates.end() ? known->second : 0, _world.LaserBeams() );
    }
    std::map< unsigned long long, int > lostPlates;
    const auto watch{ [ & ]( const Rocket & _rocket, const Hulls::eKind _kind ) {
            const auto lost{ Hulls::LostPlates( _rocket, _kind ) };
            const auto known{ m_lostPlates.find( _rocket.id ) };
            if( known != m_lostPlates.end() && near( _rocket ) )
                for( int rank{ known->second }; rank < std::min( lost, known->second + 3 ); rank++ )
                    m_wreckage.Shed( _rocket, _kind, rank );
            lostPlates.emplace( _rocket.id, lost );
        } };
    for( const auto & enemy : _world.Enemies() )
        if( !enemy.IsBoss() )
            watch( enemy.rocket, Hulls::KindOf( static_cast< int >( enemy.type ) ) );
    if( !_world.ShipDestroyed() )
        watch( _world.Ship(), Hulls::eKind::ship );
    m_lostPlates = std::move( lostPlates );

    for( const auto & piece : m_wreckage.Pieces() ) // the large ones smoke while they are hot
        if( piece.extent > 5 && piece.Heat() > 0.25 && Maths::Random( 0, 1 ) < 0.16 )
            _Smoke( piece.position, piece.momentum * 0.3, 3 + std::min( piece.extent * 0.35, 12.0 ), Maths::Random( 20, 40 ), 0.8 * piece.Heat(), piece.fire );
}


void Effects::_Live( const World & _world )
{
    for( auto & particle : m_particles ) {
        particle.age++;
        particle.momentum *= particle.drag;
        particle.position += particle.momentum;
        if( _world.SingularityActive() )
            particle.position += _world.SingularityPull( particle.position ) * 18;
        particle.angle += particle.spin;
    }
    std::erase_if( m_particles, []( const Particle & _particle ){ return _particle.age >= _particle.life; } );
    m_smokeCount = static_cast< size_t >( std::ranges::count_if( m_particles, []( const Particle & _particle ){ return _particle.kind == Particle::eKind::smoke; } ) );
    const auto expire{ []( auto & _items ) {
            for( auto & item : _items )
                item.age++;
            std::erase_if( _items, []( const auto & _item ){ return _item.age >= _item.life; } );
        } };
    m_wreckage.Update( _world );
    expire( m_flashes );
    expire( m_waves );
    for( auto & ripple : m_ripples )
        ripple.age += 1.0 / 26;
    std::erase_if( m_ripples, []( const EnergyShield::Ripple & _ripple ){ return _ripple.age >= 1; } );
    _SettleCamera();
}


void Effects::Drift( const World & _world )
{
    _Live( _world );
}


void Effects::Arrive( const World & _world )
{
    Reset();
    m_shipPosition = _world.Ship().position;
    for( int i{ 0 }; i < 3; i++ )
        m_waves.emplace_back( Wave{ m_shipPosition, 700.0 + 160 * i, 46.0 - 12 * i, -7.0 * i, 48 } );
    m_flashes.emplace_back( Flash{ m_shipPosition, { 0.55, 0.78, 1 }, 3.2, 1200, 0, 46 } );
    m_whiteOut = 0.5;
    m_trauma = 0.55;
    m_split = 0.022;
}


void Effects::Update( const World & _world )
{
    m_budget = particlesPerTick;
    const auto & ship{ _world.Ship() };
    m_shipPosition = ship.position;
    _Live( _world );

    // what just happened, the most important first:
    for( const auto & blast : _world.Blasts() )
        if( blast.age == 0 )
            _Blast( blast );
    _BreakApart( _world );
    const auto shielded{ _world.PlasmaShieldActive() };
    for( const auto & explosion : _world.Explosions() ) {
        _Explode( explosion );
        // so close to the bubble, it is what was hit:
        const auto delta{ explosion.position - ship.position };
        if( shielded && delta.DistanceSquared() < 170 * 170 && delta.DistanceSquared() > 1 && m_ripples.size() < EnergyShield::maxRipples )
            m_ripples.emplace_back( EnergyShield::Ripple{ delta.Orientation(), 0 } );
    }
    m_shieldPresence += ( ( shielded ? 1.0 : 0.0 ) - m_shieldPresence ) * ( shielded ? 0.1 : 0.3 );

    // the trail of the missiles, the smoke of what burns:
    const auto near{ [ & ]( const Vector & _position ) { return ( _position - ship.position ).DistanceSquared() < m_reach * m_reach; } };
    for( const auto & missile : _world.Missiles() )
        if( missile.rocket.engine.thrust > 0 && near( missile.rocket.position ) )
            _Smoke( missile.rocket.position + missile.rocket.dynamic.engine.position, Vector::From( missile.rocket.orientation + Maths::Random( -0.3, 0.3 ), 0.8 ), Maths::Random( 6, 9 ), Maths::Random( 22, 38 ), 0.9,
                missile.targetShip ? Color_d{ 1, 0.35, 0.3 } : Color_d{ 0.35, 0.65, 1 } );
    const auto * wreck{ _world.BossWreck() };
    for( const auto & enemy : _world.Enemies() )
        if( enemy.type == Enemy::eType::foreman && enemy.boss.phase > 0 && near( enemy.rocket.position ) && Maths::Random( 0, 1 ) < 0.18 * enemy.boss.phase )
            _Smoke( enemy.rocket.position + Vector::From( Maths::Random( 0, Maths::Pi2 ), Maths::Random( 0, enemy.rocket.dynamic.bodyRadius * 0.7 ) ), Vector{ Maths::Random( -0.4, 0.4 ), Maths::Random( -1.4, -0.5 ) },
                Maths::Random( 14, 26 ), Maths::Random( 50, 90 ), 1.3, { 1, 0.45, 0.15 } );
    if( wreck != nullptr && near( wreck->boss.rocket.position ) ) {
        const auto radius{ wreck->boss.rocket.dynamic.bodyRadius };
        const Color_d color{ wreck->boss.type == Enemy::eType::warden ? Color_d{ 0.7, 0.45, 1 } : Color_d{ 1, 0.5, 0.2 } };
        for( int i{ 0 }; i < 2; i++ )
            _Smoke( wreck->boss.rocket.position + Vector::From( Maths::Random( 0, Maths::Pi2 ), Maths::Random( 0, radius ) ), Vector::From( Maths::Random( 0, Maths::Pi2 ), Maths::Random( 0.3, 1.8 ) ), Maths::Random( 18, 40 ), Maths::Random( 40, 80 ), 1.4, color );
        m_trauma = std::max( m_trauma, 0.25 + 0.3 * wreck->Progress() );
        m_barsTicks = std::max( m_barsTicks, 20 );
    }

    // a boss shows up: the camera makes it an event
    m_bossAppeared = false;
    if( const auto * boss{ _world.Boss() } ) {
        if( boss->rocket.id != m_bossId && ( boss->rocket.position - ship.position ).Distance() < m_reach * 0.62 ) {
            m_bossId = boss->rocket.id;
            m_bossAppeared = true;
            const Color_d color{ boss->type == Enemy::eType::warden ? Color_d{ 0.7, 0.45, 1 } : Color_d{ 1, 0.55, 0.2 } };
            for( int i{ 0 }; i < 3; i++ )
                m_waves.emplace_back( Wave{ boss->rocket.position, 620, 26, -14.0 * i, 46 } );
            m_flashes.emplace_back( Flash{ boss->rocket.position, color, 4, 1100, 0, 70 } );
            m_trauma = std::max( m_trauma, 0.6 );
            m_split = std::max( m_split, 0.012 );
            m_barsTicks = 150;
        }
    }

    // the ship takes a hit, runs low, is lost:
    const auto shield{ ship.shield.value };
    if( m_shipShield >= 0 && shield < m_shipShield - 0.1 && !_world.ShipDestroyed() ) {
        const auto hit{ std::min( ( m_shipShield - shield ) / ship.shield.capacity, 0.5 ) };
        m_trauma = std::min( m_trauma + 0.10 + hit * 0.6, 0.8 );
        m_split = std::min( m_split + 0.006 + hit * 0.03, 0.03 );
        m_danger = std::min( m_danger + 0.25 + hit, 1.0 );
    }
    m_shipShield = shield;
    const auto critical{ !_world.ShipDestroyed() && shield < ship.shield.capacity * 0.25 };
    const auto alarm{ critical ? 0.22 + 0.16 * std::sin( m_time * 0.12 ) : 0.0 };
    m_danger += ( alarm - m_danger ) * 0.07;
    if( _world.ShipDestroyed() && _world.ShipDestroyedTicks() <= 1 ) {
        m_trauma = 1;
        m_split = 0.03;
        m_punch = 0.05;
    }
    m_drain += ( ( _world.ShipDestroyed() ? 1.0 : 0.0 ) - m_drain ) * 0.012;
}


void Effects::Rest()
{
    _SettleCamera();
}


void Effects::_SettleCamera()
{
    m_time++;
    m_trauma = std::max( m_trauma - 0.018, 0.0 );
    m_punch *= 0.90;
    m_split *= 0.92;
    m_whiteOut *= 0.955;
    m_barsTicks = std::max( m_barsTicks - 1, 0 );
    m_bars += ( ( m_barsTicks > 0 ? 1.0 : 0.0 ) - m_bars ) * 0.08;
    if( m_bars < 0.004 )
        m_bars = 0;
}


std::vector< EnergyShield::Ripple > Effects::ShieldRipples( const double _subTick ) const
{
    auto ripples{ m_ripples };
    for( auto & ripple : ripples )
        ripple.age = std::min( ripple.age + _subTick / 26, 1.0 );
    return ripples;
}


void Effects::Direct( PostProcess::Look & _look ) const
{
    // a smooth tremor, not a random jump: a few sines that never meet
    const auto strength{ m_trauma * m_trauma };
    const auto t{ _look.seconds * 60 };
    _look.shake = Vector{ std::sin( t * 0.93 ) + std::sin( t * 1.71 + 1.3 ) * 0.6, std::sin( t * 1.13 + 2.1 ) + std::sin( t * 1.57 + 0.4 ) * 0.6 } * ( strength * 9 );
    _look.zoom = 1 + m_punch;
    _look.aberration = 0.0008 + m_split;
    _look.bars = m_bars;
    _look.danger = m_danger;
    _look.flash = { 1, 0.98, 0.94, std::clamp( m_whiteOut * 1.15 - 0.12, 0.0, 0.74 ) };
    _look.saturation = 1.08 - 0.8 * m_drain;
    _look.exposure = 1 - 0.15 * m_drain;
    _look.vignette = 0.42 + 0.3 * m_drain;
}

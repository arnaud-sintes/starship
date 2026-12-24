#include "Wreckage.h"

#include "Items.h"


namespace
{
    constexpr Color_d none{ 0, 0, 0, 0 };
    const Mesh3D::Face brokenSide{ .color = { 0.10, 0.10, 0.12 }, .paint = 1 };
    constexpr Color_d redHot{ 1, 0.50, 0.18 }, blueHot{ 0.20, 0.62, 1 }, violetHot{ 0.72, 0.42, 1 };

    Vector3 Turned( const Vector3 & _v, const Vector3 & _axis, const double _angle ) // around a unit axis
    {
        const auto c{ std::cos( _angle ) }, s{ std::sin( _angle ) };
        return _v * c + _axis.CrossProd( _v ) * s + _axis * ( _axis.DotProd( _v ) * ( 1 - c ) );
    }

    Vector3 AnyAxis()
    {
        return ( Vector3{ Maths::Random( -1, 1 ), Maths::Random( -1, 1 ), Maths::Random( -1, 1 ) } + Vector3{ 0.01, 0, 0 } ).Normalized();
    }

    // the mining barge, cut along its frames; model units are pixels
    std::vector< Mesh3D > ForemanParts( const double _radius )
    {
        const Color_d deck{ 0.26, 0.24, 0.26 }, side{ 0.13, 0.12, 0.14 }, steel{ 0.36, 0.39, 0.44 }, amber{ 0.62, 0.38, 0.12 }, hazard{ 0.85, 0.55, 0.12 };
        const auto R{ _radius };
        std::vector< Mesh3D > parts;
        const auto both{ [ & ]( const Mesh3D & _part ) { parts.emplace_back( _part ); parts.emplace_back( _part.Mirrored() ); } };
        const std::array< std::pair< double, double >, 6 > frames{ { { -0.76, 0.40 }, { -0.42, 0.60 }, { -0.05, 0.60 }, { 0.30, 0.58 }, { 0.66, 0.46 }, { 1.0, 0.05 } } };
        for( size_t i{ 0 }; i + 1 < frames.size(); i++ ) { // the hull, both sides of the keel
            const auto & [ x0, w0 ]{ frames.at( i ) };
            const auto & [ x1, w1 ]{ frames.at( i + 1 ) };
            both( Mesh3D::Extrusion( { { x0 * R, 0.01 * R }, { x1 * R, 0.01 * R }, { x1 * R, w1 * R }, { x0 * R, w0 * R } }, -0.16 * R, 0.26 * R, deck, side, none ) );
        }
        for( const auto x : { -0.42, -0.05 } ) // the ore hoppers
            both( Mesh3D::Box( x * R, ( x + 0.26 ) * R, 0.24 * R, 0.50 * R, 0.26 * R, 0.46 * R, amber, side, none ) );
        both( Mesh3D::Box( -0.55 * R, 0.20 * R, 0.78 * R, 1.02 * R, -0.10 * R, 0.20 * R, steel, side, none ) ); // the outrigger pods
        parts.emplace_back( Mesh3D::Extrusion( { { 0.5 * R, 0 }, { 0.38 * R, 0.16 * R }, { -0.1 * R, 0.18 * R }, { -0.1 * R, -0.18 * R }, { 0.38 * R, -0.16 * R } }, 0.26 * R, 0.42 * R, steel, side, none ) ); // the spine
        parts.emplace_back( Mesh3D::Box( -0.5 * R, -0.12 * R, -0.18 * R, 0.18 * R, 0.26 * R, 0.52 * R, steel, side, none ) ); // the bridge
        parts.emplace_back( Mesh3D::Lathe( { { 1.0 * R, 0.24 * R }, { 1.3 * R, 0.17 * R }, { 1.62 * R, 0 } }, 10, 0, 0, [ & ]( const int, const int _segment ) { return _segment % 2 == 0 ? steel : side; }, none, 0.7, 0.02 ) ); // the drill
        parts.emplace_back( Mesh3D::Lathe( { { -1.25 * R, 0.36 * R }, { -0.95 * R, 0.24 * R }, { -0.76 * R, 0.14 * R } }, 10, 0, 0, [ & ]( const int, const int ) { return steel; }, none ) ); // the engine bell
        for( int ring{ 0 }; ring < 2; ring++ ) // the cutter rings
            for( int i{ 0 }; i < 8; i++ ) {
                const auto place{ [ & ]( const int _i ) { const auto a{ Maths::Pi2 * _i / 8 }; return Vector3{ ( 1.05 + 0.12 * ring ) * R, std::cos( a ) * ( 0.5 + 0.1 * ring ) * R, std::sin( a ) * ( 0.5 + 0.1 * ring ) * R }; } };
                parts.emplace_back( Mesh3D::Beam( place( i ), place( i + 1 ), 0.035 * R, i % 2 == 0 ? hazard : side, none ) );
            }
        return parts;
    }

    // the sentinel: its crystal shell, its crown, its rings
    std::vector< Mesh3D > WardenParts( const double _radius )
    {
        const auto r{ _radius * 0.85 };
        const Color_d ice{ 0.42, 0.62, 0.88 }, purple{ 0.28, 0.19, 0.50 };
        auto parts{ Mesh3D::Shell( r, 0.45, [ & ]( const int _index, const Vector3 &, Mesh3D::Face & _face ) { _face.color = _index % 5 == 0 ? ice : purple; }, brokenSide, false ) };
        for( int i{ 0 }; i < 8; i++ ) {
            const auto a{ Maths::Pi2 * i / 8 };
            const Vector3 direction{ std::cos( a ), std::sin( a ), 0.2 };
            parts.emplace_back( Mesh3D::Beam( direction * r, direction * ( r + 85 ), 5, i % 2 == 0 ? ice : purple, none ) );
        }
        for( int ring{ 0 }; ring < 3; ring++ )
            for( int i{ 0 }; i < 10; i++ ) {
                const auto place{ [ & ]( const int _i ) { const auto a{ Maths::Pi2 * _i / 10 }; return ( Vector3{ std::cos( a ), std::sin( a ), 0 } * ( r * ( 1.35 + 0.27 * ring ) ) ).RotatedX( 0.9 - ring * 0.8 ).RotatedY( ring * 0.7 ); } };
                parts.emplace_back( Mesh3D::Beam( place( i ), place( i + 1 ), 4.5 - ring * 0.7, i % 2 == 0 ? ice : purple, none ) );
            }
        return parts;
    }

    // a dead world: thick chunks of crust, burning blue inside
    std::vector< Mesh3D > PlanetParts( const double _radius, const Vector & _position )
    {
        const auto seed{ _position.u * 0.013 + _position.v * 0.029 };
        const auto large{ _radius > 45 };
        auto parts{ Mesh3D::Shell( _radius * 0.96, 0.42, [ & ]( const int _index, const Vector3 &, Mesh3D::Face & _face ) {
                const auto shade{ 0.75 + 0.5 * std::fmod( _index * 0.6180339, 1.0 ) };
                _face.color = { 0.20 * shade, 0.21 * shade, 0.26 * shade };
            }, brokenSide, large ) };
        for( auto & part : parts )
            part = part.Transformed( [ & ]( const Vector3 & _point ) { // nothing round is left
                    return _point * ( 1 + 0.10 * std::sin( _point.x * 0.21 + seed ) * std::sin( _point.y * 0.17 + seed * 2 ) * std::sin( _point.z * 0.19 + 1 ) );
                } );
        return parts;
    }
}


void Wreckage::_Throw( Mesh3D && _part, const MeshBatch::Pose & _pose, const Vector & _momentum, const double _strength, const double _life, const double _heat, const Color_d & _fire, const double _skin, const double _scale )
{
    if( _part.vertices.empty() )
        return;
    Vector3 center;
    for( const auto & vertex : _part.vertices )
        center = center + vertex * ( 1.0 / static_cast< double >( _part.vertices.size() ) );
    double extent{ 0 };
    for( auto & vertex : _part.vertices ) {
        vertex = ( vertex - center ) * _scale;
        extent = std::max( extent, vertex.DotProd( vertex ) );
    }
    const auto away{ _pose.Turned( center ) };
    Piece piece;
    piece.mesh = std::move( _part );
    piece.position = _pose.Project( center );
    const auto distance{ std::sqrt( away.x * away.x + away.y * away.y ) };
    const auto outward{ distance > 0.5 ? Vector{ away.x / distance, away.y / distance } : Vector::From( Maths::Random( 0, Maths::Pi2 ), 1 ) };
    piece.momentum = _momentum + outward * ( _strength * Maths::Random( 0.25, 1.30 ) ) + Vector::From( Maths::Random( 0, Maths::Pi2 ), _strength * Maths::Random( 0, 0.45 ) );
    piece.x = _pose.x;
    piece.y = _pose.y;
    piece.z = _pose.z;
    piece.axis = AnyAxis();
    piece.extent = std::sqrt( extent );
    piece.spin = Maths::Random( 0.05, 0.22 ) / ( 1 + piece.extent * 0.02 ); // the heavy ones are slower
    piece.life = _life * Maths::Random( 0.7, 1.25 );
    piece.heat = _heat * Maths::Random( 0.6, 1.2 );
    piece.skin = _skin;
    piece.fire = _fire;
    if( m_pieces.size() >= m_maxPieces )
        m_pieces.erase( m_pieces.begin() );
    m_pieces.emplace_back( std::move( piece ) );
}


void Wreckage::Break( const World::Loss & _loss, const int _lostPlates, const int _guns )
{
    using eKind = World::Loss::eKind;
    const auto & rocket{ _loss.rocket };
    const auto crowded{ m_pieces.size() > m_maxPieces * 2 / 3 }; // a chain of explosions: only the largest parts
    const auto throwAll{ [ & ]( std::vector< Mesh3D > && _parts, const MeshBatch::Pose & _pose, const double _strength, const double _life, const double _heat, const Color_d & _fire, const double _skin = 0.5 ) {
            for( size_t i{ 0 }; i < _parts.size(); i++ )
                if( !crowded || i % 3 == 0 )
                    _Throw( std::move( _parts.at( i ) ), _pose, rocket.momentum * 0.6, _strength, _life, _heat, _fire, _skin );
        } };
    switch( _loss.kind ) {
        case eKind::ship:
        case eKind::enemy:
        case eKind::missile: {
            if( _loss.kind == eKind::enemy && _loss.type == Enemy::eType::foreman )
                return throwAll( ForemanParts( rocket.dynamic.bodyRadius ), MeshBatch::Pose::Flying( rocket.position, rocket.orientation + Maths::Pi, 0 ), 6.5, 210, 2.2, redHot );
            if( _loss.kind == eKind::enemy && _loss.type == Enemy::eType::warden )
                return throwAll( WardenParts( rocket.dynamic.bodyRadius ), { rocket.position }, 7, 210, 1.9, violetHot, 0.18 );
            const auto kind{ _loss.kind == eKind::ship ? Hulls::eKind::ship : ( _loss.kind == eKind::missile ? Hulls::eKind::missile : Hulls::KindOf( static_cast< int >( _loss.type ) ) ) };
            const auto life{ _loss.kind == eKind::ship ? 190.0 : ( _loss.kind == eKind::missile ? 45.0 : 95.0 ) };
            return throwAll( Hulls::Parts( rocket, kind, _guns, _lostPlates ), MeshBatch::Pose::Flying( rocket.position, rocket.orientation + Maths::Pi, 0 ),
                _loss.kind == eKind::ship ? 2.6 : 3.4, life, 1.7, redHot );
        }
        case eKind::mine: return throwAll( Items::MineParts( false, _loss.radius ), { rocket.position }, 4, 60, 1.5, redHot );
        case eKind::gravityMine: return throwAll( Items::MineParts( true, _loss.radius ), { rocket.position }, 4, 60, 1.6, { 1, 0.25, 0.25 } );
        case eKind::attractor: {
            auto parts{ PlanetParts( _loss.radius, rocket.position ) };
            for( auto & part : parts ) // the rest of it is dust
                if( const auto size{ Maths::Random( 0, 1 ) }; size > 0.42 )
                    _Throw( std::move( part ), { rocket.position }, {}, 2.4 + _loss.radius * 0.02, 60 + 110 * size, 1.9, blueHot, 0.03, 0.25 + 0.85 * size * size );
            return;
        }
    }
}


void Wreckage::Shed( const Rocket & _rocket, const Hulls::eKind _kind, const int _rank )
{
    _Throw( Hulls::ArmorPlate( _rocket, _kind, _rank ), MeshBatch::Pose::Flying( _rocket.position, _rocket.orientation + Maths::Pi, 0 ), _rocket.momentum * 0.7, 2.6, 80, 1.8, redHot );
}


void Wreckage::Update( const World & _world )
{
    for( auto & piece : m_pieces ) {
        piece.age++;
        piece.momentum *= 0.985;
        piece.position += piece.momentum;
        if( _world.SingularityActive() )
            piece.position += _world.SingularityPull( piece.position ) * 18;
        piece.x = Turned( piece.x, piece.axis, piece.spin );
        piece.y = Turned( piece.y, piece.axis, piece.spin );
        piece.z = Turned( piece.z, piece.axis, piece.spin );
    }
    std::erase_if( m_pieces, []( const Piece & _piece ){ return _piece.age >= _piece.life; } );
}


MeshBatch::Pose Wreckage::PoseOf( const Piece & _piece, const Vector & _origin )
{
    return { _origin, _piece.x, _piece.y, _piece.z };
}


MeshBatch::Tint Wreckage::TintOf( const Piece & _piece )
{
    const auto heat{ _piece.Heat() };
    const auto cooling{ std::exp( -_piece.age / 30 ) }; // from its own color to a deep red (or what stands for it)
    const auto left{ std::clamp( ( 1 - _piece.age / _piece.life ) * 3.5, 0.0, 1.0 ) };
    const auto surface{ _piece.skin * heat };
    return { 0.62, { std::pow( _piece.fire.r, 2.4 - 1.6 * cooling ) * surface, std::pow( _piece.fire.g, 2.4 - 1.6 * cooling ) * surface, std::pow( _piece.fire.b, 2.4 - 1.6 * cooling ) * surface }, left };
}


std::array< MeshBatch::Paint, 1 > Wreckage::PaintsOf( const Piece & _piece )
{
    const auto heat{ 1.5 * _piece.Heat() };
    return { { { { 0.10 + _piece.fire.r * heat, 0.10 + _piece.fire.g * heat, 0.12 + _piece.fire.b * heat }, std::min( heat, 0.8 ) } } };
}

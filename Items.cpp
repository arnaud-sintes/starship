#include "Items.h"


namespace
{
    constexpr Color_d none{ 0, 0, 0, 0 };
    constexpr Color_d metal{ 0.46, 0.50, 0.58 }, dark{ 0.13, 0.15, 0.20 };

    enum class eScheme : size_t { red, green, blue, violet };

    struct GoodyInfo
    {
        const char * letter;
        eScheme scheme;
    };

    GoodyInfo InfoOf( const Goody::eType _type )
    {
        switch( _type ) {
            case Goody::eType::laserUp: return { "L", eScheme::red };
            case Goody::eType::homingMissiles: return { "H", eScheme::green };
            case Goody::eType::magneticMines: return { "M", eScheme::green };
            case Goody::eType::plasmaShield: return { "S", eScheme::green };
            case Goody::eType::shieldAdd: return { "S", eScheme::blue };
            case Goody::eType::propellantAdd: return { "P", eScheme::blue };
            case Goody::eType::turret: return { "T", eScheme::green };
            case Goody::eType::repulsor: return { "R", eScheme::red };
            case Goody::eType::decoy: return { "D", eScheme::green };
            case Goody::eType::emp: return { "E", eScheme::green };
            case Goody::eType::overdrive: return { "O", eScheme::blue };
            case Goody::eType::singularity: return { "X", eScheme::violet };
            case Goody::eType::blossom: return { "B", eScheme::red };
            case Goody::eType::hellstorm:
            default: return { "W", eScheme::green };
        }
    }

    Color_d ColorOf( const eScheme _scheme, const double _pulse ) // _pulse: [ 0, 1 ]
    {
        switch( _scheme ) {
            case eScheme::red: return { 1, 0.34, 0.12 + 0.40 * _pulse };
            case eScheme::green: return { 0.18, 1, 0.20 + 0.50 * _pulse };
            case eScheme::blue: return { 0.22, 0.38 + 0.40 * _pulse, 1 };
            case eScheme::violet:
            default: return { 0.72, 0.28 + 0.25 * _pulse, 1 };
        }
    }

    // turns a part modelled along x toward a direction
    Mesh3D Toward( const Mesh3D & _mesh, const Vector3 & _direction )
    {
        const auto reference{ std::abs( _direction.z ) < 0.9 ? Vector3{ 0, 0, 1 } : Vector3{ 0, 1, 0 } };
        const auto side{ reference.CrossProd( _direction ).Normalized() };
        const auto up{ _direction.CrossProd( side ) };
        return _mesh.Transformed( [ & ]( const Vector3 & _point ) { return _direction * _point.x + side * _point.y + up * _point.z; } );
    }

    // a naval mine of radius 12: a faceted ball and its horns, evenly spread (fibonacci sphere). Paints: 1 the horn tips, 2 the seams or the core
    Mesh3D MineMesh( const int _horns, const double _tip, const double _width, const Color_d & _body, const Color_d & _horn, const Color_d & _edge, const bool _cracked )
    {
        auto mesh{ Mesh3D::Icosphere( 12, [ & ]( const int _index, const Vector3 &, Mesh3D::Face & _face ) {
                _face.color = _body;
                _face.edge = _edge;
                _face.edgeWidth = 1;
                if( _cracked && _index % 4 == 1 ) // the fire inside shows
                    _face.paint = 2;
            }, false ) };
        constexpr double goldenAngle{ 2.399963229728653 };
        for( int i{ 0 }; i < _horns; i++ ) {
            const auto y{ 1 - 2 * ( i + 0.5 ) / _horns };
            const auto ring{ std::sqrt( 1 - y * y ) };
            auto horn{ Mesh3D::Lathe( { { 9, _width * 1.25 }, { 9 + ( _tip - 9 ) * 0.62, _width * 0.8 }, { _tip, _cracked ? 0 : _width * 0.9 } }, 5, 0, 0, [ & ]( const int, const int ) { return _horn; }, none ) };
            for( size_t face{ 5 }; face < horn.faces.size(); face++ ) // the outer band
                horn.faces.at( face ).paint = 1;
            if( !_cracked ) {
                horn.faces.at( 10 ).paint = 0; // the hidden end
                horn.faces.back().paint = 1;
            }
            mesh.Append( Toward( horn, Vector3{ std::cos( goldenAngle * i ) * ring, y, std::sin( goldenAngle * i ) * ring } ) );
        }
        return mesh;
    }

    Mesh3D::Outline Polygon( const int _sides, const double _radius, const double _turn = 0 )
    {
        Mesh3D::Outline outline;
        for( int i{ 0 }; i < _sides; i++ )
            outline.emplace_back( _radius * std::cos( _turn + Maths::Pi2 * i / _sides ), _radius * std::sin( _turn + Maths::Pi2 * i / _sides ) );
        return outline;
    }

    // a medallion of radius 1, its shape telling the family. Paints: 1 the rim, 2 the plate behind the letter
    Mesh3D PodMesh( const eScheme _scheme )
    {
        const auto sides{ _scheme == eScheme::red ? 6 : ( _scheme == eScheme::green ? 8 : ( _scheme == eScheme::blue ? 12 : 4 ) ) };
        const auto turn{ _scheme == eScheme::violet ? 0.0 : Maths::Pi / sides };
        const auto size{ _scheme == eScheme::violet ? 1.14 : 1.0 };
        auto mesh{ Mesh3D::Extrusion( Polygon( sides, size, turn ), -0.30, -0.12, dark, metal, none ) };
        mesh.Append( Mesh3D::Extrusion( Polygon( sides, size * 0.97, turn ), -0.12, 0.10, metal, metal, none ).Painted( 1 ) );
        mesh.Append( Mesh3D::Extrusion( Polygon( sides, size * 0.80, turn ), 0.10, 0.26, dark, metal, none ) );
        const auto top{ mesh.faces.size() - 2 }; // see Extrusion: the sides, the top, the bottom
        mesh.faces.at( top ).paint = 2;
        return mesh;
    }

    Mesh3D RingMesh( const double _radius, const double _tube, const int _segments, const int _lit, const int _sides = 4 )
    {
        return Mesh3D::Torus( _radius, _tube, _segments, _sides, [ & ]( const int _segment, const int, Mesh3D::Face & _face ) {
                _face.color = metal;
                _face.paint = _segment % _lit == 0 ? 1 : 0;
            } );
    }
}


Items::Items()
    : m_mine{ [] { // the player's: a magnetic belt around it
            auto mesh{ MineMesh( 8, 18.5, 1.7, { 0.10, 0.34, 0.20 }, metal, { 0.20, 0.95, 0.50, 0.55 }, false ) };
            mesh.Append( RingMesh( 12.6, 1.5, 14, 2 ) );
            return mesh;
        }() }
    , m_gravityMine{ MineMesh( 13, 22.5, 1.9, { 0.30, 0.07, 0.12 }, { 0.42, 0.20, 0.24 }, { 1.5, 0.22, 0.28, 0.6 }, true ) }
    , m_decoy{ [] {
            auto mesh{ Mesh3D::Lathe( { { -1.05, 0 }, { -0.35, 0.34 }, { -0.12, 0.42 }, { 0.12, 0.42 }, { 0.35, 0.34 }, { 1.05, 0 } }, 6, 0, 0, []( const int, const int ) { return metal; }, none ) };
            for( size_t face{ 12 }; face < 18; face++ ) // the middle band
                mesh.faces.at( face ).paint = 1;
            return mesh.Transformed( []( const Vector3 & _point ) { return _point.RotatedY( -Maths::PiHalf ); } ); // standing
        }() }
    , m_decoyRing{ RingMesh( 0.85, 0.09, 12, 3 ) }
    , m_turret{ [] {
            auto mesh{ Mesh3D::Extrusion( Polygon( 8, 7, Maths::Pi / 8 ), -2.5, 1, { 0.26, 0.40, 0.60 }, dark, none ) };
            mesh.Append( Mesh3D::Extrusion( Polygon( 8, 7.6, Maths::Pi / 8 ), -1.2, -0.2, metal, metal, none ).Painted( 1 ) );
            mesh.Append( Mesh3D::Extrusion( Polygon( 6, 4.4 ), 1, 3.6, { 0.55, 0.75, 1 }, metal, none ) );
            mesh.Append( Mesh3D::Extrusion( Polygon( 6, 2 ), 3.6, 4.4, metal, metal, none ).Painted( 1 ) );
            for( const auto y : { -1.8, 1.8 } ) {
                mesh.Append( Mesh3D::Beam( { 2, y, 2.4 }, { 13, y, 2.4 }, 0.8, metal, none ) );
                mesh.Append( Mesh3D::Beam( { 13, y, 2.4 }, { 14.6, y, 2.4 }, 1, metal, none ).Painted( 2 ) );
            }
            return mesh;
        }() }
    , m_pods{ PodMesh( eScheme::red ), PodMesh( eScheme::green ), PodMesh( eScheme::blue ), PodMesh( eScheme::violet ) }
{
    for( auto & ring : m_podRings )
        ring = RingMesh( 1.42, 0.085, 15, 3, 3 );
}


std::vector< Mesh3D > Items::MineParts( const bool _gravity, const double _radius )
{
    const auto scale{ _radius / ( _gravity ? 15 : 19 ) }; // see Draw
    const Color_d body{ _gravity ? Color_d{ 0.30, 0.07, 0.12 } : Color_d{ 0.10, 0.34, 0.20 } };
    const auto shards{ Mesh3D::Shell( 12 * scale, 0.5, [ & ]( const int, const Vector3 &, Mesh3D::Face & _face ) { _face.color = body; }, { .color = dark, .paint = 1 }, false ) };
    std::vector< Mesh3D > parts;
    for( size_t i{ 0 }; i < shards.size(); i += 2 ) // the half of it: there can be many mines
        parts.emplace_back( shards.at( i ) );
    const auto tip{ _gravity ? 22.5 : 18.5 };
    for( int i{ 0 }; i < 6; i++ ) {
        const auto angle{ Maths::Pi2 * ( i + 0.3 ) / 6 };
        const auto horn{ Mesh3D::Lathe( { { 9, 2.3 }, { tip, _gravity ? 0.0 : 1.6 } }, 5, 0, 0, [ & ]( const int, const int ) { return _gravity ? Color_d{ 0.42, 0.20, 0.24 } : metal; }, none ) };
        parts.emplace_back( Toward( horn.Transformed( [ & ]( const Vector3 & _point ) { return _point * scale; } ), Vector3{ std::cos( angle ), std::sin( angle ), i % 2 == 0 ? 0.4 : -0.4 }.Normalized() ) );
    }
    return parts;
}


void Items::DrawHalo( const Mine & _mine, const NanoVGRenderer::Frame & _frame, const Vector & _position ) const
{
    // bright glow so the mine pops against the void:
    const auto pulse{ ( std::sin( _mine.grow ) + 1 ) * 0.5 };
    _frame.GradientCircle( _position, _mine.dynamic.radius * 2.6, Color_d{ 0.25, 1, 0.5, 0.30 + pulse * 0.15 }, Color_d{ 0.05, 0.4, 0.2, 0 } );
}


void Items::DrawHalo( const GravityMine & _mine, const NanoVGRenderer::Frame & _frame, const Vector & _position ) const
{
    // the pull field, purple-red, then the glow of the mine:
    const auto pulse{ ( std::sin( _mine.grow ) + 1 ) * 0.5 };
    _frame.GradientCircle( _position, GravityMine::pullRange * 0.6, Color_d{ 0.2, 0.02, 0.12, 0.3 + pulse * 0.15 }, Color_d{ 0.08, 0, 0.06, 0 } );
    _frame.GradientCircle( _position, _mine.dynamic.radius * 3.2, Color_d{ 1, 0.15, 0.3, 0.4 + pulse * 0.2 }, Color_d{ 0.5, 0.05, 0.15, 0 } );
}


void Items::DrawHalo( const Goody & _goody, const NanoVGRenderer::Frame & _frame, const Vector & _position ) const
{
    const auto pulse{ ( std::sin( _goody.grow ) + 1 ) * 0.5 };
    const auto color{ ColorOf( InfoOf( _goody.type ).scheme, pulse ) };
    _frame.GradientCircle( _position, _goody.dynamic.radius * 2.8, { color.r, color.g, color.b, 0.32 + pulse * 0.14 }, { color.r, color.g, color.b, 0 } );
}


void Items::Draw( const Mine & _mine, const Vector & _position, MeshBatch & _batch, const Lights & _lights ) const
{
    // each one tumbles with its own phase:
    const auto phase{ _mine.position.u * 0.017 + _mine.position.v * 0.031 };
    const auto pulse{ ( std::sin( _mine.grow ) + 1 ) * 0.5 };
    const std::array< MeshBatch::Paint, 1 > paints{ { { Color_d{ 0.30, 1, 0.52 }.Lit( 0.75 + 0.55 * pulse ), 0.8 } } };
    _batch.Add( m_mine, MeshBatch::Pose::Tumbling( _position, _mine.grow * 0.22 + phase, 0.5 + _mine.grow * 0.14 + phase * 0.7, _mine.dynamic.radius / 19 ), _lights, paints );
}


void Items::Draw( const GravityMine & _mine, const Vector & _position, MeshBatch & _batch, const Lights & _lights ) const
{
    const auto pulse{ ( std::sin( _mine.grow ) + 1 ) * 0.5 };
    const std::array< MeshBatch::Paint, 2 > paints{ { { Color_d{ 1, 0.30, 0.34 }.Lit( 0.8 + 0.4 * pulse ), 0.8 }, { Color_d{ 1, 0.34, 0.14 }.Lit( 0.7 + 0.9 * pulse ), 1 } } };
    _batch.Add( m_gravityMine, MeshBatch::Pose::Tumbling( _position, _mine.spin, 0.5 + _mine.spin * 0.63, _mine.dynamic.radius / 15 ), _lights, paints );
}


void Items::Draw( const Goody & _goody, const Vector & _position, MeshBatch & _batch, const Lights & _lights )
{
    const auto info{ InfoOf( _goody.type ) };
    const auto pulse{ ( std::sin( _goody.grow ) + 1 ) * 0.5 };
    const auto color{ ColorOf( info.scheme, pulse ) };
    const std::array< MeshBatch::Paint, 2 > paints{ { { color, 0.85 }, { { 0.04 + color.r * 0.16, 0.04 + color.g * 0.16, 0.05 + color.b * 0.16 }, 0.25 } } };
    const auto radius{ _goody.dynamic.radius };
    // the ring tumbles freely, the medallion only sways: its letter must stay readable
    _batch.Add( m_podRings.at( static_cast< size_t >( info.scheme ) ), MeshBatch::Pose::Tumbling( _position, _goody.grow * 0.31, _goody.grow * 0.23, radius ), _lights, paints );
    const auto pose{ MeshBatch::Pose::Tumbling( _position, 0.42 * std::sin( _goody.grow * 0.37 ), 0.36 * std::sin( _goody.grow * 0.29 + 1 ), radius ) };
    _batch.Add( m_pods.at( static_cast< size_t >( info.scheme ) ), pose, _lights, paints );
    m_letters.emplace_back( Letter{ info.letter, pose.Project( { 0, 0, 0.27 } ), pose.x.Oblique() * ( 1 / radius ), pose.y.Oblique() * ( 1 / radius ), radius * 1.5 } );
}


void Items::DrawDecoy( const Vector & _position, const double _phase, MeshBatch & _batch, const Lights & _lights ) const
{
    const auto pulse{ ( std::sin( _phase * Maths::Pi2 ) + 1 ) * 0.5 };
    const std::array< MeshBatch::Paint, 1 > paints{ { { Color_d{ 1, 0.68, 0.24 }.Lit( 1 + 0.9 * pulse ), 1 } } };
    _batch.Add( m_decoyRing, MeshBatch::Pose::Tumbling( _position, _phase * 3.1, _phase * 2.3, 14 ), _lights, paints );
    _batch.Add( m_decoy, MeshBatch::Pose::Tumbling( _position, 0.35 * std::sin( _phase * 2 ), 0.4 + 0.3 * std::cos( _phase * 1.7 ), 14 ), _lights, paints );
}


void Items::DrawTurret( const Vector & _position, const double _heading, MeshBatch & _batch, const Lights & _lights ) const
{
    constexpr std::array< MeshBatch::Paint, 2 > paints{ { { { 0.45, 0.75, 1 }, 0.9 }, { { 1, 0.45, 0.55 }, 1 } } };
    _batch.Add( m_turret, MeshBatch::Pose::Flying( _position, _heading, 0 ), _lights, paints );
}


void Items::DrawLetters( const NanoVGRenderer::Frame & _frame )
{
    for( const auto & [ text, origin, x, y, size ] : m_letters )
        _frame.TextOn( origin + y * ( size * 0.1 ), x, y, "openSansBold", size, text, Color_d{ 1, 1, 1 }.Lit( 1.15 ) );
    m_letters.clear();
}

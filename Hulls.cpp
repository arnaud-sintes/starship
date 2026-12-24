#include "Hulls.h"

#include <numeric>

#include "Enemy.h"


namespace
{
    // the faces whose color changes with time:
    enum ePaint : int
    {
        seam = 1,   // between the armor plates
        fuel,       // and the three following ones: the bands of the tanks, from the engine to the front
        throat = fuel + 4,
        canopy,
        muzzle,
        rail,       // what carries the armor plates
        plate,      // and the following ones: the armor plates
    };
    constexpr int maxPlates{ 14 };
    constexpr size_t paintCount{ ePaint::plate + maxPlates - 1 };

    constexpr Color_d none{ 0, 0, 0, 0 };
    constexpr Color_d metal{ 0.34, 0.38, 0.46 }, dark{ 0.10, 0.12, 0.17 }, white{ 0.60, 0.65, 0.74 };

    Color_d Tinted( const Color_d & _color, const double _brightness ) { return { _color.r * _brightness, _color.g * _brightness, _color.b * _brightness }; }

    // the drawn size of the main engine: some enemies have a nozzle larger than themselves
    double Bell( const Rocket & _rocket ) { return std::min( _rocket.dynamic.nozzleRadius, _rocket.dynamic.boundingBoxRadius * 1.4 ); }
    double BellStart( const double _radius ) { return -0.55 * _radius; }
    double BellEnd( const double _radius, const double _bell ) { return BellStart( _radius ) - 0.72 * _bell; }
    constexpr double strongEngine{ 0.94 }; // of the ship (level 3 and above): two side nozzles help the main one

    using Profile = std::vector< std::pair< double, double > >;

    // a body turned around x, flattened, one color per band
    Mesh3D Body( const Profile & _profile, const int _segments, const double _flat, const std::vector< Color_d > & _bands, const double _z = 0 )
    {
        return Mesh3D::Lathe( _profile, _segments, 0, 0, [ & ]( const int _band, const int ) { return _bands.at( std::min( static_cast< size_t >( _band ), _bands.size() - 1 ) ); },
            none, 1, 0, Maths::Pi / _segments ).Transformed( [ & ]( const Vector3 & _point ) { return Vector3{ _point.x, _point.y, _point.z * _flat + _z }; } );
    }

    Mesh3D Plate( const Mesh3D::Outline & _outline, const double _z0, const double _z1, const Color_d & _top, const Color_d & _side )
    {
        return Mesh3D::Extrusion( _outline, _z0, _z1, _top, _side, none );
    }

    Mesh3D Block( const double _x0, const double _x1, const double _y0, const double _y1, const double _z0, const double _z1, const Color_d & _top, const Color_d & _side )
    {
        return Plate( { { _x0, _y0 }, { _x1, _y0 }, { _x1, _y1 }, { _x0, _y1 } }, _z0, _z1, _top, _side );
    }

    // the parts of a hull: one mesh when it is drawn, each on its own way when it is destroyed
    struct Assembly
    {
        struct Part
        {
            Mesh3D mesh;
            std::vector< Mesh3D > pieces; // what it breaks into, when it does not stay whole
            int plate{ -1 };              // index of the armor plate it is
        };
        std::vector< Part > parts;

        void Append( const Mesh3D & _mesh, const std::vector< Mesh3D > & _pieces = {}, const int _plate = -1 ) { parts.emplace_back( Part{ _mesh, _pieces, _plate } ); }
        void Append( const Assembly & _other ) { parts.insert( parts.end(), _other.parts.begin(), _other.parts.end() ); }
        Mesh3D Whole() const
        {
            Mesh3D mesh;
            for( const auto & part : parts )
                mesh.Append( part.mesh );
            return mesh;
        }
    };

    void AddBoth( Assembly & _hull, const Mesh3D & _part ) // on both sides
    {
        _hull.Append( _part );
        _hull.Append( _part.Mirrored() );
    }

    // a fuselage, which breaks in two at one of the points of its profile
    void AddBody( Assembly & _hull, const Profile & _profile, const int _segments, const double _flat, const std::vector< Color_d > & _bands, const size_t _break )
    {
        const auto at{ static_cast< std::ptrdiff_t >( _break ) };
        const std::vector< Color_d > rear( _bands.begin(), _bands.begin() + at ), front( _bands.begin() + at, _bands.end() );
        _hull.Append( Body( _profile, _segments, _flat, _bands ),
            { Body( Profile( _profile.begin(), _profile.begin() + at + 1 ), _segments, _flat, rear ), Body( Profile( _profile.begin() + at, _profile.end() ), _segments, _flat, front ) } );
    }

    // a bell nozzle, its throat glowing with the thrust
    Mesh3D Engine( const double _x, const double _y, const double _z, const double _bell, const Color_d & _color )
    {
        constexpr int segments{ 10 };
        auto mesh{ Mesh3D::Lathe( { { _x, 0.20 * _bell }, { _x - 0.22 * _bell, 0.30 * _bell }, { _x - 0.50 * _bell, 0.40 * _bell }, { _x - 0.72 * _bell, 0.50 * _bell } }, segments, _y, _z,
            [ & ]( const int _band, const int ) { return _band == 0 ? dark : ( _band == 1 ? metal : _color ); }, none ) };
        mesh.faces.back().paint = ePaint::throat; // the last cap: the open end
        return mesh;
    }

    // a tank along x, its bands being the gauge
    Mesh3D Tank( const double _x0, const double _x1, const double _y, const double _z, const double _radius )
    {
        constexpr int segments{ 8 };
        const auto cap{ std::min( _radius * 0.8, ( _x1 - _x0 ) * 0.2 ) };
        const auto band{ ( _x1 - _x0 - cap * 2 ) / 4 };
        const auto x{ _x0 + cap };
        auto mesh{ Mesh3D::Lathe( { { _x0, _radius * 0.45 }, { x, _radius }, { x + band, _radius }, { x + band * 2, _radius }, { x + band * 3, _radius }, { x + band * 4, _radius }, { _x1, _radius * 0.45 } },
            segments, _y, _z, []( const int, const int ) { return white; }, none ) };
        for( int i{ 0 }; i < 4; i++ )
            for( int k{ 0 }; k < segments; k++ )
                mesh.faces.at( static_cast< size_t >( ( i + 1 ) * segments + k ) ).paint = ePaint::fuel + i;
        return mesh;
    }

    // three quarters of a ring, open at the back: more plates and thicker ones as the shield grows, on a thin rail
    Assembly Armor( const double _outer, const double _thickness, const int _plates )
    {
        Assembly armor;
        Mesh3D rail;
        const auto inner{ _outer - std::max( _thickness, 1.7 ) };
        constexpr double from{ -Maths::Pi * 0.75 }, span{ Maths::Pi * 1.5 };
        const auto step{ span / _plates }, gap{ std::min( 1.5 / _outer, step * 0.3 ) };
        const auto height{ 1.3 + _thickness * 0.35 };
        const auto sector{ [ & ]( const double _a, const double _b, const double _r0, const double _r1, const double _z ) {
                return Plate( { { _r0 * std::cos( _a ), _r0 * std::sin( _a ) }, { _r1 * std::cos( _a ), _r1 * std::sin( _a ) }, { _r1 * std::cos( _b ), _r1 * std::sin( _b ) }, { _r0 * std::cos( _b ), _r0 * std::sin( _b ) } },
                    -_z, _z, white, metal );
            } };
        for( int i{ 0 }; i < _plates; i++ ) {
            const auto a{ from + step * i }, b{ a + step };
            const auto cuts{ static_cast< int >( std::ceil( step / 0.42 ) ) }; // keeps it round
            Mesh3D plate;
            for( int cut{ 0 }; cut < cuts; cut++ ) {
                const auto width{ ( step - gap ) / cuts };
                const auto start{ a + gap * 0.5 + width * cut };
                plate.Append( sector( start, start + width, inner, _outer, height ).Painted( ePaint::plate + i ) );
                rail.Append( sector( start, start + width, inner + 0.55 * ( _outer - inner ), _outer - 0.15, height * 0.35 ).Painted( ePaint::rail ) );
            }
            armor.Append( plate, {}, i );
            if( i + 1 < _plates )
                rail.Append( sector( b - gap * 0.5, b + gap * 0.5, inner + 0.2, _outer - 0.2, height * 0.8 ).Painted( ePaint::seam ) );
        }
        armor.parts.insert( armor.parts.begin(), Assembly::Part{ rail } );
        return armor;
    }

    int PlateCount( const Hulls::eKind _kind, const double _armor )
    {
        switch( _kind ) {
            case Hulls::eKind::ship: return std::clamp( static_cast< int >( std::lround( 4 + _armor * 1.7 ) ), 6, maxPlates );
            case Hulls::eKind::chaser:
            case Hulls::eKind::sniper: return std::clamp( static_cast< int >( std::lround( 5 + _armor * 1.2 ) ), 6, 12 );
            default: return 0; // no armor
        }
    }

    // the order in which the plates go: never two neighbors in a row
    std::vector< int > PlateOrder( const int _plates )
    {
        std::vector< int > order( static_cast< size_t >( _plates ) );
        std::iota( order.begin(), order.end(), 0 );
        std::ranges::sort( order, {}, []( const int _plate ) { return std::fmod( ( _plate + 1 ) * 0.6180339887, 1.0 ); } );
        return order;
    }

    struct Build
    {
        double R;          // the hit circle, hull included
        double armor;      // thickness of the shield
        double tank;       // radius given by the propellant capacity
        double bell;
        double enginePower, rotatorPower;
        int guns;
        Color_d color;
    };

    Assembly Ship( const Build & _b )
    {
        const auto R{ _b.R };
        const auto color{ _b.color };
        Assembly hull;
        // the wings carry everything, out to the pods:
        AddBoth( hull, Plate( { { 0.22 * R, 0.30 * R }, { -0.02 * R, 0.96 * R }, { -0.66 * R, 1.02 * R }, { -0.50 * R, 0.30 * R } }, -0.07 * R, 0.05 * R, Tinted( color, 0.62 ), dark ) );
        AddBoth( hull, Plate( { { -0.60 * R, 1.00 * R }, { -0.98 * R, 1.42 * R }, { -1.16 * R, 1.42 * R }, { -0.88 * R, 1.00 * R } }, -0.05 * R, 0.05 * R, color, dark ) ); // tail fins
        // the armor ring:
        hull.Append( Armor( R, _b.armor, PlateCount( Hulls::eKind::ship, _b.armor ) ) );
        // the tanks, longer and fatter with their capacity, reaching out of the open back of the ring:
        const auto tankRadius{ 0.72 + _b.tank * 0.42 };
        AddBoth( hull, Tank( -0.40 * R - _b.tank * 0.75, 0.05 * R + _b.tank * 0.55, 0.62 * R, 0.10 * R, tankRadius ) );
        // the main engine, helped by two side ones when it is strong:
        hull.Append( Engine( BellStart( R ), 0, 0, _b.bell, Tinted( color, 0.55 ) ) );
        if( _b.enginePower > strongEngine )
            AddBoth( hull, Engine( BellStart( R ) + 0.05 * R, 0.40 * R, -0.05 * R, _b.bell * 0.42, Tinted( color, 0.55 ) ) );
        // the fuselage, its spine and its canopy:
        AddBody( hull, { { -0.72 * R, 0.26 * R }, { -0.42 * R, 0.42 * R }, { 0.18 * R, 0.42 * R }, { 0.72 * R, 0.27 * R }, { 1.12 * R, 0.13 * R }, { 1.38 * R, 0 } }, 8, 0.66, { dark, metal, white, color, white }, 2 );
        hull.Append( Block( -0.60 * R, -0.02 * R, -0.10 * R, 0.10 * R, 0.20 * R, 0.44 * R, color, Tinted( color, 0.5 ) ) );
        hull.Append( Body( { { 0.08 * R, 0 }, { 0.24 * R, 0.17 * R }, { 0.52 * R, 0.15 * R }, { 0.84 * R, 0 } }, 6, 0.9, { white }, 0.21 * R ).Painted( ePaint::canopy ) );
        // the thruster pods on the wing tips: the jets come out of them
        const auto pod{ 0.6 + _b.rotatorPower * 125 };
        AddBoth( hull, Block( -0.28 * R - pod, 0.28 * R + pod, R - pod * 0.55, R + pod * 0.75, -pod * 0.55, pod * 0.75, metal, dark ) );
        for( const auto x : { -0.28 * R, 0.28 * R } )
            AddBoth( hull, Block( x - pod * 0.55, x + pod * 0.55, R + pod * 0.75, R + pod * 1.25, -pod * 0.35, pod * 0.5, dark, dark ) );
        // the guns in front of them, one more pair every two beams:
        const auto pairs{ std::max( _b.guns / 2, 1 ) };
        const auto gauge{ _b.guns > 1 ? 1.0 : 0.8 };
        for( int i{ 0 }; i < pairs; i++ ) {
            const auto y{ R + ( i - ( pairs - 1 ) * 0.5 ) * 2.9 };
            const auto tip{ 1.06 * R + ( i % 2 == 0 ? 0.0 : 2.5 ) };
            AddBoth( hull, Mesh3D::Beam( { 0.18 * R, y, 0.10 * R }, { tip, y, 0.10 * R }, gauge, metal, none ) );
            AddBoth( hull, Mesh3D::Beam( { tip, y, 0.10 * R }, { tip + 2, y, 0.10 * R }, gauge * 1.25, white, none ).Painted( ePaint::muzzle ) );
        }
        return hull;
    }

    Assembly Chaser( const Build & _b )
    {
        const auto R{ _b.R };
        const auto color{ _b.color };
        Assembly hull;
        AddBoth( hull, Plate( { { -0.05 * R, 0.30 * R }, { -0.70 * R, 1.38 * R }, { -1.10 * R, 1.30 * R }, { -0.62 * R, 0.30 * R } }, -0.06 * R, 0.05 * R, Tinted( color, 0.55 ), dark ) ); // swept wings
        hull.Append( Armor( R, _b.armor, PlateCount( Hulls::eKind::chaser, _b.armor ) ) );
        // the claws, closing in front:
        AddBoth( hull, Plate( { { 0.30 * R, 0.72 * R }, { 0.45 * R, 1.18 * R }, { 1.05 * R, 1.02 * R }, { 0.95 * R, 0.72 * R } }, -0.10 * R, 0.16 * R, color, Tinted( color, 0.4 ) ) );
        AddBoth( hull, Plate( { { 0.95 * R, 0.72 * R }, { 1.05 * R, 1.02 * R }, { 1.72 * R, 0.30 * R } }, -0.06 * R, 0.12 * R, white, metal ) );
        hull.Append( Engine( BellStart( R ), 0, 0, _b.bell, Tinted( color, 0.5 ) ) );
        AddBody( hull, { { -0.74 * R, 0.24 * R }, { -0.25 * R, 0.52 * R }, { 0.40 * R, 0.40 * R }, { 0.92 * R, 0.16 * R }, { 1.05 * R, 0 } }, 6, 0.62, { dark, Tinted( color, 0.75 ), metal, dark }, 2 );
        const auto tankRadius{ 0.12 * R + _b.tank * 0.16 };
        hull.Append( Tank( -0.62 * R, 0.10 * R, 0, 0.34 * R, tankRadius ) ); // on its back
        hull.Append( Body( { { 0.22 * R, 0 }, { 0.36 * R, 0.20 * R }, { 0.60 * R, 0.17 * R }, { 0.80 * R, 0 } }, 6, 0.9, { white }, 0.20 * R ).Painted( ePaint::canopy ) ); // its eye
        return hull;
    }

    Assembly Wasp( const Build & _b )
    {
        const auto R{ _b.R };
        const auto color{ _b.color };
        Assembly hull;
        AddBoth( hull, Plate( { { 0.42 * R, 0.18 * R }, { -0.10 * R, 1.30 * R }, { -0.46 * R, 1.36 * R }, { -0.05 * R, 0.18 * R } }, 0.10 * R, 0.18 * R, Tinted( white, 0.8 ), dark ) ); // two pairs of thin wings
        AddBoth( hull, Plate( { { -0.10 * R, 0.18 * R }, { -0.68 * R, 0.98 * R }, { -0.98 * R, 0.98 * R }, { -0.52 * R, 0.18 * R } }, 0.04 * R, 0.10 * R, Tinted( white, 0.6 ), dark ) );
        hull.Append( Engine( -0.72 * R, 0, 0, _b.bell * 0.62, dark ) );
        AddBody( hull, { { -0.92 * R, 0.20 * R }, { -0.68 * R, 0.40 * R }, { -0.40 * R, 0.46 * R }, { -0.10 * R, 0.44 * R }, { 0.20 * R, 0.36 * R }, { 0.48 * R, 0.34 * R }, { 0.78 * R, 0.16 * R } }, 8, 0.8,
            { color, dark, color, dark, color, dark }, 3 ); // striped
        AddBoth( hull, Mesh3D::Beam( { 0.52 * R, 0.20 * R, 0.16 * R }, { 0.70 * R, 0.22 * R, 0.20 * R }, 0.10 * R, white, none ).Painted( ePaint::canopy ) ); // two eyes
        hull.Append( Body( { { 0.78 * R, 0.15 * R }, { 1.10 * R, 0.10 * R }, { 1.80 * R, 0 } }, 5, 1, { white } ).Painted( ePaint::muzzle ) ); // the sting
        return hull;
    }

    Assembly Sniper( const Build & _b )
    {
        const auto R{ _b.R };
        const auto color{ _b.color };
        Assembly hull;
        AddBoth( hull, Plate( { { 0.02 * R, 0.28 * R }, { -0.12 * R, 1.62 * R }, { -0.42 * R, 1.62 * R }, { -0.52 * R, 0.28 * R } }, -0.06 * R, 0.05 * R, Tinted( color, 0.5 ), dark ) ); // outriggers
        AddBoth( hull, Block( -0.62 * R, 0.34 * R, 1.55 * R, 1.76 * R, -0.10 * R, 0.14 * R, color, Tinted( color, 0.4 ) ) );
        hull.Append( Armor( R, _b.armor, PlateCount( Hulls::eKind::chaser, _b.armor ) ) );
        hull.Append( Engine( BellStart( R ), 0, 0, _b.bell, Tinted( color, 0.5 ) ) );
        AddBoth( hull, Tank( -0.66 * R, 0.10 * R, 0.52 * R, 0.08 * R, 0.10 * R + _b.tank * 0.3 ) );
        AddBody( hull, { { -0.74 * R, 0.22 * R }, { -0.35 * R, 0.36 * R }, { 0.30 * R, 0.34 * R }, { 0.78 * R, 0.22 * R } }, 8, 0.72, { dark, metal, Tinted( color, 0.8 ) }, 1 );
        // the rail gun, charged between its two rails:
        AddBoth( hull, Mesh3D::Beam( { 0.40 * R, 0.13 * R, 0.10 * R }, { 2.35 * R, 0.13 * R, 0.10 * R }, 0.055 * R, metal, none ) );
        hull.Append( Mesh3D::Beam( { 0.55 * R, 0, 0.10 * R }, { 2.25 * R, 0, 0.10 * R }, 0.045 * R, white, none ).Painted( ePaint::muzzle ) );
        for( const auto x : { 0.95, 1.40, 1.85 } )
            hull.Append( Block( x * R, ( x + 0.10 ) * R, -0.21 * R, 0.21 * R, 0.02 * R, 0.21 * R, dark, dark ) );
        hull.Append( Body( { { -0.10 * R, 0 }, { 0.02 * R, 0.15 * R }, { 0.26 * R, 0.13 * R }, { 0.40 * R, 0 } }, 6, 0.9, { white }, 0.24 * R ).Painted( ePaint::canopy ) ); // the scope
        return hull;
    }

    Assembly MissileHull( const Build & _b )
    {
        const auto R{ _b.R };
        const auto color{ _b.color };
        Assembly hull;
        AddBoth( hull, Plate( { { -0.35 * R, 0.22 * R }, { -0.85 * R, 0.86 * R }, { -1.12 * R, 0.86 * R }, { -0.98 * R, 0.22 * R } }, -0.04 * R, 0.05 * R, color, dark ) ); // fins
        AddBoth( hull, Plate( { { 0.62 * R, 0.22 * R }, { 0.40 * R, 0.52 * R }, { 0.28 * R, 0.52 * R }, { 0.30 * R, 0.22 * R } }, -0.04 * R, 0.05 * R, color, dark ) );
        AddBody( hull, { { -1.08 * R, 0.24 * R }, { -0.90 * R, 0.30 * R }, { 0.55 * R, 0.30 * R }, { 0.78 * R, 0.30 * R }, { 1.12 * R, 0.21 * R }, { 1.45 * R, 0 } }, 6, 1, { dark, white, color, white, color }, 2 );
        for( auto & part : hull.parts )
            for( auto & face : part.mesh.faces )
                if( face.color.r == color.r && face.color.g == color.g && face.color.b == color.b )
                    face.glow = 0.45; // told apart at a glance: whose missile it is
        return hull;
    }

    Build BuildOf( const Rocket & _rocket, const int _guns )
    {
        return { _rocket.dynamic.boundingBoxRadius, _rocket.dynamic.bodyStrokeWidth, _rocket.dynamic.propellantRadius, Bell( _rocket ), _rocket.engine.power, _rocket.rotator.power, _guns, _rocket.color };
    }

    Assembly Make( const Hulls::eKind _kind, const Build & _build )
    {
        switch( _kind ) {
            case Hulls::eKind::ship: return Ship( _build );
            case Hulls::eKind::wasp: return Wasp( _build );
            case Hulls::eKind::sniper: return Sniper( _build );
            case Hulls::eKind::missile: return MissileHull( _build );
            default: return Chaser( _build );
        }
    }

    // once torn off, nothing is lit from the inside any more
    Mesh3D Dead( Mesh3D _mesh )
    {
        for( auto & face : _mesh.faces ) {
            if( face.paint > 0 )
                face.color = Tinted( face.color, 0.55 );
            face.paint = 0;
            face.glow = 0;
        }
        return _mesh;
    }
}


Hulls::eKind Hulls::KindOf( const int _enemyType )
{
    switch( static_cast< Enemy::eType >( _enemyType ) ) {
        case Enemy::eType::wasp: return eKind::wasp;
        case Enemy::eType::sniper: return eKind::sniper;
        default: return eKind::chaser;
    }
}


std::vector< Hulls::Nozzle > Hulls::MainNozzles( const Rocket & _rocket, const eKind _kind )
{
    const auto R{ _rocket.dynamic.boundingBoxRadius };
    const auto bell{ Bell( _rocket ) };
    const auto back{ [ & ]( const double _distance, const double _side ) { return Vector::From( _rocket.orientation, _distance ) + Vector::From( _rocket.orientation + Maths::PiHalf, _side ); } };
    if( _kind == eKind::missile )
        return { { back( 1.05 * R, 0 ), 0.34 * R } };
    if( _kind == eKind::wasp )
        return { { back( 0.72 * R + 0.72 * 0.62 * bell, 0 ), 0.31 * bell } };
    std::vector< Nozzle > nozzles{ { back( -BellEnd( R, bell ), 0 ), 0.5 * bell } };
    if( _kind == eKind::ship && _rocket.engine.power > strongEngine )
        for( const auto side : { -0.40, 0.40 } )
            nozzles.emplace_back( Nozzle{ back( -BellEnd( R, bell * 0.42 ) - 0.05 * R, side * R ), 0.21 * bell } );
    return nozzles;
}


int Hulls::LostPlates( const Rocket & _rocket, const eKind _kind )
{
    const auto shield{ std::clamp( _rocket.shield.value / _rocket.shield.capacity, 0.0, 1.0 ) };
    return static_cast< int >( ( 1 - shield ) * PlateCount( _kind, _rocket.dynamic.bodyStrokeWidth ) );
}


Mesh3D Hulls::ArmorPlate( const Rocket & _rocket, const eKind _kind, const int _rank )
{
    const auto count{ PlateCount( _kind, _rocket.dynamic.bodyStrokeWidth ) };
    if( _rank < 0 || _rank >= count )
        return {};
    const auto armor{ Armor( _rocket.dynamic.boundingBoxRadius, _rocket.dynamic.bodyStrokeWidth, count ) };
    const auto index{ PlateOrder( count ).at( static_cast< size_t >( _rank ) ) };
    return Dead( std::ranges::find( armor.parts, index, &Assembly::Part::plate )->mesh );
}


std::vector< Mesh3D > Hulls::Parts( const Rocket & _rocket, const eKind _kind, const int _guns, const int _lostPlates )
{
    const auto order{ PlateOrder( PlateCount( _kind, _rocket.dynamic.bodyStrokeWidth ) ) };
    std::vector< Mesh3D > parts;
    for( const auto & part : Make( _kind, BuildOf( _rocket, _guns ) ).parts ) {
        if( part.plate >= 0 && std::ranges::find( order, part.plate ) - order.begin() < _lostPlates )
            continue;
        if( !part.mesh.faces.empty() && part.mesh.faces.front().paint == ePaint::rail )
            continue; // too thin to be seen flying
        if( part.pieces.empty() )
            parts.emplace_back( Dead( part.mesh ) );
        for( const auto & piece : part.pieces )
            parts.emplace_back( Dead( piece ) );
    }
    return parts;
}


void Hulls::Draw( const Rocket & _rocket, const eKind _kind, const int _guns, const Vector & _position, MeshBatch & _batch, const std::vector< LightField::Light > & _lights )
{
    // banking into its turns:
    const auto roll{ std::clamp( -_rocket.rotationMomentum * 5, -0.5, 0.5 ) };
    DrawAt( _rocket, _kind, _guns, MeshBatch::Pose::Flying( _position, _rocket.orientation + Maths::Pi, roll ), _batch, _lights );
}


void Hulls::DrawAt( const Rocket & _rocket, const eKind _kind, const int _guns, const MeshBatch::Pose & _pose, MeshBatch & _batch, const std::vector< LightField::Light > & _lights )
{
    const auto build{ BuildOf( _rocket, _guns ) };
    const Key key{ static_cast< double >( _kind ), build.R, build.armor, build.tank, build.bell, build.enginePower, build.rotatorPower, static_cast< double >( build.guns ), build.color.r, build.color.g, build.color.b, 0 };
    auto found{ m_meshes.find( key ) };
    if( found == m_meshes.end() ) {
        if( m_meshes.size() >= 96 ) // every chaser is different: forget the old ones
            m_meshes.clear();
        found = m_meshes.emplace( key, Make( _kind, build ).Whole() ).first;
    }

    // the state of the rocket, as light:
    std::array< MeshBatch::Paint, paintCount > paints;
    const auto paint{ [ & ]( const int _index ) -> MeshBatch::Paint & { return paints.at( static_cast< size_t >( _index ) - 1 ); } };
    const auto shield{ std::clamp( _rocket.shield.value / _rocket.shield.capacity, 0.0, 1.0 ) };
    const auto shieldOn{ shield >= 0.25 || ( _rocket.shieldBlink++ / 4 ) % 2 == 0 ? 1.0 : 0.15 };
    const MeshBatch::Paint armor{ { 0.62 + 0.20 * ( 1 - shield ), 0.10 + 0.56 * shield, 0.12 + 0.64 * shield }, 0.05 + 0.30 * ( 1 - shield ) * shieldOn };
    const auto order{ PlateOrder( PlateCount( _kind, build.armor ) ) };
    const auto lost{ LostPlates( _rocket, _kind ) };
    for( int rank{ 0 }; rank < static_cast< int >( order.size() ); rank++ )
        paint( ePaint::plate + order.at( static_cast< size_t >( rank ) ) ) = rank < lost ? MeshBatch::Paint{ none } : armor;
    paint( ePaint::rail ) = { { 0.20 + 0.25 * ( 1 - shield ), 0.10 + 0.12 * shield, 0.12 + 0.18 * shield }, 0.10 + 0.25 * ( 1 - shield ) * shieldOn };
    paint( ePaint::seam ) = { Color_d{ shieldOn, ( 0.15 + 0.70 * shield ) * shieldOn, ( 0.12 + 0.88 * shield ) * shieldOn }.Lit( 0.9 ), 1 };
    const auto fuel{ std::clamp( _rocket.propellant.value / _rocket.propellant.capacity, 0.0, 1.0 ) };
    const auto fuelOn{ fuel >= 0.25 || ( _rocket.propellantBlink++ / 4 ) % 2 == 0 ? 1.0 : 0.1 };
    for( int i{ 0 }; i < 4; i++ ) {
        const auto lit{ std::clamp( fuel * 4 - i, 0.0, 1.0 ) * fuelOn };
        paint( ePaint::fuel + i ) = { { 0.10 + lit * ( 0.90 - 0.38 * fuel ), 0.11 + lit * ( 0.12 + 0.18 * fuel ), 0.15 + lit * ( 0.05 + 0.80 * fuel ) }, 0.70 * lit };
    }
    const auto thrust{ std::clamp( _rocket.engine.thrust / _rocket.engine.power, 0.0, 1.0 ) };
    paint( ePaint::throat ) = { { 0.12 + 1.6 * thrust, 0.09 + 0.95 * thrust, 0.10 + 0.55 * thrust }, 0.3 + 0.7 * thrust };
    paint( ePaint::canopy ) = { _kind == eKind::ship ? Color_d{ 0.42, 1, 1.05 } : Color_d{ 1, 0.30, 0.30 }, _kind == eKind::ship ? 0.75 : 0.95 };
    paint( ePaint::muzzle ) = { _kind == eKind::ship ? Color_d{ 0.55, 1, 0.45 } : Color_d{ 1.1, 0.32, 0.10 }, 0.9 };
    _batch.Add( found->second, _pose, _lights, paints );
}

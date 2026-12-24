#include "Mesh3D.h"

#include <map>


namespace
{
    const Vector3 viewer{ Vector3::Viewer() };
    const Vector3 light{ Vector3{ -0.5, -0.35, 0.8 }.Normalized() }; // the sun, from the upper left
    const Vector3 shine{ ( light + viewer.Normalized() ).Normalized() }; // the normal that reflects it to the viewer

    // turns the face around when it looks toward _inside
    void OrientFace( const std::vector< Vector3 > & _vertices, Mesh3D::Face & _face, const Vector3 & _inside )
    {
        if( Mesh3D::Normal( _vertices, _face.corners ).DotProd( Mesh3D::Middle( _vertices, _face.corners ) - _inside ) < 0 )
            std::ranges::reverse( _face.corners );
    }
}


Vector3 Mesh3D::Normal( const std::vector< Vector3 > & _vertices, const std::vector< int > & _corners )
{
    Vector3 normal;
    for( size_t i{ 0 }; i < _corners.size(); i++ ) {
        const auto & p{ _vertices.at( static_cast< size_t >( _corners.at( i ) ) ) };
        const auto & q{ _vertices.at( static_cast< size_t >( _corners.at( ( i + 1 ) % _corners.size() ) ) ) };
        normal.x += ( p.y - q.y ) * ( p.z + q.z );
        normal.y += ( p.z - q.z ) * ( p.x + q.x );
        normal.z += ( p.x - q.x ) * ( p.y + q.y );
    }
    return normal;
}


Vector3 Mesh3D::Middle( const std::vector< Vector3 > & _vertices, const std::vector< int > & _corners )
{
    Vector3 sum;
    for( const auto corner : _corners )
        sum = sum + _vertices.at( static_cast< size_t >( corner ) );
    return sum * ( 1.0 / static_cast< double >( _corners.size() ) );
}


Color_d Mesh3D::Shade( const Color_d & _color, const double _glow, const Vector3 & _point, const Vector3 & _normal, const std::vector< LightField::Light > & _lights )
{
    const auto sun{ 0.30 + 0.92 * std::max( 0.0, _normal.DotProd( light ) ) };
    const auto mirror{ std::max( 0.0, _normal.DotProd( shine ) ) };
    const auto mirror4{ mirror * mirror * mirror * mirror }, mirror8{ mirror4 * mirror4 };
    const auto reflection{ 0.35 * mirror8 * mirror8 * mirror8 * mirror4 }; // ^28, without the cost of std::pow
    const auto received{ _glow < 1 ? LightField::Shade( _lights, _point, _normal ) : Color_d{ 0, 0, 0 } };
    const auto channel{ [ & ]( const double _own, const double _light ) {
            const auto held{ _light / ( 1 + 0.30 * _light ) }; // a blast at point-blank range does not erase the shape
            return ( _own * ( sun + 1.5 * held ) + reflection + 0.10 * held ) * ( 1 - _glow ) + _own * 1.7 * _glow;
        } };
    return { channel( _color.r, received.r ), channel( _color.g, received.g ), channel( _color.b, received.b ), _color.a };
}


Mesh3D Mesh3D::Extrusion( const Outline & _outline, const double _z0, const double _z1, const Color_d & _top, const Color_d & _side, const Color_d & _edge, const double _edgeWidth )
{
    Mesh3D mesh;
    const auto count{ static_cast< int >( _outline.size() ) };
    for( const auto & [ x, y ] : _outline )
        mesh.vertices.emplace_back( Vector3{ x, y, _z1 } );
    for( const auto & [ x, y ] : _outline )
        mesh.vertices.emplace_back( Vector3{ x, y, _z0 } );
    Face top{ {}, _top, 0, _edge, _edgeWidth };
    Face bottom{ {}, _top, 0, _edge, _edgeWidth };
    for( int i{ 0 }; i < count; i++ ) {
        top.corners.emplace_back( i );
        bottom.corners.emplace_back( count + i );
        mesh.faces.emplace_back( Face{ { count + i, count + ( i + 1 ) % count, ( i + 1 ) % count, i }, _side, 0, _edge, _edgeWidth * 0.6 } );
    }
    mesh.faces.emplace_back( std::move( top ) );
    mesh.faces.emplace_back( std::move( bottom ) );
    mesh._Orient();
    return mesh;
}


Mesh3D Mesh3D::Box( const double _x0, const double _x1, const double _y0, const double _y1, const double _z0, const double _z1, const Color_d & _top, const Color_d & _side, const Color_d & _edge, const double _edgeWidth )
{
    return Extrusion( { { _x0, _y0 }, { _x1, _y0 }, { _x1, _y1 }, { _x0, _y1 } }, _z0, _z1, _top, _side, _edge, _edgeWidth );
}


Mesh3D Mesh3D::Beam( const Vector3 & _from, const Vector3 & _to, const double _halfWidth, const Color_d & _color, const Color_d & _edge, const double _edgeWidth )
{
    const auto axis{ ( _to - _from ).Normalized() };
    const auto reference{ std::abs( axis.z ) < 0.9 ? Vector3{ 0, 0, 1 } : Vector3{ 1, 0, 0 } };
    const auto e1{ axis.CrossProd( reference ).Normalized() * _halfWidth };
    const auto e2{ axis.CrossProd( e1 ).Normalized() * _halfWidth };
    Mesh3D mesh;
    for( const auto & end : { _from, _to } )
        for( const auto & [ a, b ] : std::array< std::pair< double, double >, 4 >{ { { 1, 1 }, { -1, 1 }, { -1, -1 }, { 1, -1 } } } )
            mesh.vertices.emplace_back( end + e1 * a + e2 * b );
    for( int i{ 0 }; i < 4; i++ )
        mesh.faces.emplace_back( Face{ { i, ( i + 1 ) % 4, 4 + ( i + 1 ) % 4, 4 + i }, _color, 0, _edge, _edgeWidth } );
    mesh.faces.emplace_back( Face{ { 0, 1, 2, 3 }, _color, 0, _edge, _edgeWidth } );
    mesh.faces.emplace_back( Face{ { 4, 5, 6, 7 }, _color, 0, _edge, _edgeWidth } );
    mesh._Orient();
    return mesh;
}


Mesh3D Mesh3D::Lathe( const std::vector< std::pair< double, double > > & _profile, const int _segments, const double _y, const double _z,
    const std::function< Color_d( int, int ) > & _color, const Color_d & _edge, const double _valley, const double _twist, const double _spin )
{
    Mesh3D mesh;
    const auto rings{ static_cast< int >( _profile.size() ) };
    for( const auto & [ x, radius ] : _profile )
        for( int k{ 0 }; k < _segments; k++ ) {
            const auto angle{ _spin + _twist * ( x - _profile.front().first ) + Maths::Pi2 * k / _segments };
            const auto r{ radius * ( k % 2 == 1 ? _valley : 1.0 ) };
            mesh.vertices.emplace_back( Vector3{ x, _y + r * std::cos( angle ), _z + r * std::sin( angle ) } );
        }
    const auto index{ [ & ]( const int _ring, const int _segment ) { return _ring * _segments + _segment % _segments; } };
    const auto middle{ ( _profile.front().first + _profile.back().first ) * 0.5 };
    for( int j{ 0 }; j + 1 < rings; j++ ) {
        const auto x{ ( _profile.at( static_cast< size_t >( j ) ).first + _profile.at( static_cast< size_t >( j ) + 1 ).first ) * 0.5 };
        for( int k{ 0 }; k < _segments; k++ ) {
            Face face{ { index( j, k ), index( j, k + 1 ), index( j + 1, k + 1 ), index( j + 1, k ) }, _color( j, k ), 0, _edge, 1 };
            OrientFace( mesh.vertices, face, Vector3{ x, _y, _z } ); // outward: away from the axis
            mesh.faces.emplace_back( std::move( face ) );
        }
    }
    for( const auto ring : { 0, rings - 1 } ) { // the end caps, unless the solid closes to a point
        if( _profile.at( static_cast< size_t >( ring ) ).second <= 0 )
            continue;
        Face cap{ {}, _color( std::min( ring, rings - 2 ), 0 ), 0, _edge, 1 };
        for( int k{ 0 }; k < _segments; k++ )
            cap.corners.emplace_back( index( ring, k ) );
        OrientFace( mesh.vertices, cap, Vector3{ middle, _y, _z } );
        mesh.faces.emplace_back( std::move( cap ) );
    }
    return mesh;
}


Mesh3D Mesh3D::Torus( const double _radius, const double _tube, const int _segments, const int _sides, const std::function< void( int, int, Face & ) > & _style )
{
    Mesh3D mesh;
    for( int j{ 0 }; j < _segments; j++ ) {
        const auto theta{ Maths::Pi2 * j / _segments };
        for( int k{ 0 }; k < _sides; k++ ) {
            const auto phi{ Maths::Pi2 * k / _sides };
            const auto radial{ _radius + _tube * std::cos( phi ) };
            mesh.vertices.emplace_back( Vector3{ radial * std::cos( theta ), radial * std::sin( theta ), _tube * std::sin( phi ) } );
        }
    }
    const auto index{ [ & ]( const int _segment, const int _side ) { return ( _segment % _segments ) * _sides + _side % _sides; } };
    for( int j{ 0 }; j < _segments; j++ )
        for( int k{ 0 }; k < _sides; k++ ) {
            Face face;
            face.corners = { index( j, k ), index( j + 1, k ), index( j + 1, k + 1 ), index( j, k + 1 ) };
            _style( j, k, face );
            const auto theta{ Maths::Pi2 * ( j + 0.5 ) / _segments };
            OrientFace( mesh.vertices, face, Vector3{ _radius * std::cos( theta ), _radius * std::sin( theta ), 0 } ); // outward: away from the tube axis
            mesh.faces.emplace_back( std::move( face ) );
        }
    return mesh;
}


Mesh3D Mesh3D::Icosphere( const double _radius, const std::function< void( int, const Vector3 &, Face & ) > & _style, const bool _fine )
{
    Mesh3D mesh;
    const auto t{ ( 1 + std::sqrt( 5.0 ) ) * 0.5 };
    for( const auto & point : std::array< Vector3, 12 >{ { { -1, t, 0 }, { 1, t, 0 }, { -1, -t, 0 }, { 1, -t, 0 }, { 0, -1, t }, { 0, 1, t },
                { 0, -1, -t }, { 0, 1, -t }, { t, 0, -1 }, { t, 0, 1 }, { -t, 0, -1 }, { -t, 0, 1 } } } )
        mesh.vertices.emplace_back( point.Normalized() * _radius );
    std::vector< std::array< int, 3 > > triangles{ { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 }, { 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
        { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 }, { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 } };
    std::map< std::pair< int, int >, int > middles;
    const auto middle{ [ & ]( const int _a, const int _b ) {
            const auto key{ std::minmax( _a, _b ) };
            const auto found{ middles.find( key ) };
            if( found != middles.end() )
                return found->second;
            mesh.vertices.emplace_back( ( ( mesh.vertices.at( static_cast< size_t >( _a ) ) + mesh.vertices.at( static_cast< size_t >( _b ) ) ).Normalized() ) * _radius );
            return middles.emplace( key, static_cast< int >( mesh.vertices.size() ) - 1 ).first->second;
        } };
    std::vector< std::array< int, 3 > > subdivided;
    if( !_fine )
        subdivided = triangles;
    else for( const auto & [ a, b, c ] : triangles ) {
        const auto ab{ middle( a, b ) }, bc{ middle( b, c ) }, ca{ middle( c, a ) };
        subdivided.insert( subdivided.end(), { { a, ab, ca }, { b, bc, ab }, { c, ca, bc }, { ab, bc, ca } } );
    }
    int index{ 0 };
    for( const auto & triangle : subdivided ) {
        Face face;
        face.corners = { triangle[ 0 ], triangle[ 1 ], triangle[ 2 ] };
        _style( index++, Mesh3D::Middle( mesh.vertices, face.corners ).Normalized(), face );
        mesh.faces.emplace_back( std::move( face ) );
    }
    mesh._Orient();
    return mesh;
}


std::vector< Mesh3D > Mesh3D::Shell( const double _radius, const double _thickness, const std::function< void( int, const Vector3 &, Face & ) > & _style, const Face & _inside, const bool _fine )
{
    std::vector< Mesh3D > shards;
    const auto sphere{ Icosphere( _radius, _style, _fine ) };
    for( const auto & face : sphere.faces ) {
        Mesh3D shard;
        for( const auto depth : { 1.0, 1 - _thickness * 0.45, 1 - _thickness } )
            for( const auto corner : face.corners )
                shard.vertices.emplace_back( sphere.vertices.at( static_cast< size_t >( corner ) ) * depth );
        shard.faces.emplace_back( face );
        shard.faces.back().corners = { 0, 1, 2 };
        for( const auto & corners : std::array< std::vector< int >, 3 >{ { { 0, 1, 4, 3 }, { 1, 2, 5, 4 }, { 2, 0, 3, 5 } } } ) { // the crust, seen from the side
            shard.faces.emplace_back( face );
            shard.faces.back().color = face.color * 0.75;
            shard.faces.back().corners = corners;
        }
        for( const auto & corners : std::array< std::vector< int >, 4 >{ { { 6, 7, 8 }, { 3, 4, 7, 6 }, { 4, 5, 8, 7 }, { 5, 3, 6, 8 } } } ) { // what it covered
            shard.faces.emplace_back( _inside );
            shard.faces.back().corners = corners;
        }
        shard._Orient();
        shards.emplace_back( std::move( shard ) );
    }
    return shards;
}


Mesh3D Mesh3D::Glowing( const double _glow ) const
{
    auto mesh{ *this };
    for( auto & face : mesh.faces )
        face.glow = _glow;
    return mesh;
}


Mesh3D Mesh3D::Transformed( const std::function< Vector3( const Vector3 & ) > & _transform ) const
{
    auto mesh{ *this };
    for( auto & vertex : mesh.vertices )
        vertex = _transform( vertex );
    return mesh;
}


Mesh3D Mesh3D::Painted( const int _paint ) const
{
    auto mesh{ *this };
    for( auto & face : mesh.faces )
        face.paint = _paint;
    return mesh;
}


Mesh3D Mesh3D::Mirrored() const
{
    auto mesh{ *this };
    for( auto & vertex : mesh.vertices )
        vertex.y = -vertex.y;
    for( auto & face : mesh.faces )
        std::ranges::reverse( face.corners ); // still seen from outside
    return mesh;
}


void Mesh3D::Append( const Mesh3D & _other )
{
    const auto first{ static_cast< int >( vertices.size() ) };
    vertices.insert( vertices.end(), _other.vertices.begin(), _other.vertices.end() );
    for( auto face : _other.faces ) {
        for( auto & corner : face.corners )
            corner += first;
        faces.emplace_back( std::move( face ) );
    }
}


void Mesh3D::_Orient()
{
    Vector3 sum;
    for( const auto & vertex : vertices )
        sum = sum + vertex;
    const auto inside{ sum * ( 1.0 / static_cast< double >( vertices.size() ) ) };
    for( auto & face : faces )
        OrientFace( vertices, face, inside );
}


// --------------
Scene3D::Scene3D( const Vector & _origin, const double _heading, const double _scale, const double _roll, const std::vector< LightField::Light > & _lights )
    : m_origin{ _origin }
    , m_scale{ _scale }
    , m_roll{ _roll }
    , m_forward{ Vector::From( _heading, 1 ) }
    , m_across{ Vector::From( _heading + Maths::PiHalf, 1 ) }
    , m_lights{ _lights }
{}


Vector3 Scene3D::World( const Vector3 & _model ) const
{
    const auto rolled{ _model.RotatedX( m_roll ) };
    return { ( m_forward.u * rolled.x + m_across.u * rolled.y ) * m_scale, ( m_forward.v * rolled.x + m_across.v * rolled.y ) * m_scale, rolled.z * m_scale };
}


Vector Scene3D::Project( const Vector3 & _world ) const
{
    return m_origin + _world.Oblique();
}


void Scene3D::Add( const Mesh3D & _mesh )
{
    std::vector< Vector3 > world;
    world.reserve( _mesh.vertices.size() );
    for( const auto & vertex : _mesh.vertices )
        world.emplace_back( World( vertex ) );
    for( const auto & face : _mesh.faces ) {
        auto normal{ Mesh3D::Normal( world, face.corners ) };
        const auto length{ std::sqrt( normal.DotProd( normal ) ) };
        if( length < 1e-9 )
            continue;
        normal = normal * ( 1 / length );
        if( normal.DotProd( viewer ) <= 0.001 ) // turned away
            continue;
        Item item;
        const auto middle{ Mesh3D::Middle( world, face.corners ) };
        item.depth = middle.DotProd( viewer );
        for( const auto corner : face.corners )
            item.polygon.emplace_back( Project( world.at( static_cast< size_t >( corner ) ) ) );
        // the sun and its reflection, the lights around, and what the face emits by itself (beyond 1, it blooms):
        const auto shade{ [ & ]( const Vector3 & _point, const Vector3 & _normal ) {
                return Mesh3D::Shade( face.color, face.glow, { m_origin.u + _point.x, m_origin.v + _point.y, _point.z }, _normal, m_lights );
            } };
        // a large face is shaded from its brightest corner to its darkest one, as if it were slightly domed:
        double extent{ 0 };
        for( const auto corner : face.corners ) {
            const auto path{ world.at( static_cast< size_t >( corner ) ) - middle };
            extent = std::max( extent, std::sqrt( path.DotProd( path ) ) );
        }
        if( extent < 9 )
            item.fill = shade( middle, normal );
        else {
            item.shaded = true;
            double brightest{ -1 }, darkest{ 1e9 };
            for( size_t i{ 0 }; i < face.corners.size(); i++ ) {
                const auto & corner{ world.at( static_cast< size_t >( face.corners.at( i ) ) ) };
                const auto domed{ normal + ( corner - middle ) * ( 0.38 / extent ) };
                const auto color{ shade( corner, domed * ( 1 / std::sqrt( domed.DotProd( domed ) ) ) ) };
                const auto brightness{ color.r + color.g + color.b };
                if( brightness > brightest ) {
                    brightest = brightness;
                    item.fill = color;
                    item.fillFrom = item.polygon.at( i );
                }
                if( brightness < darkest ) {
                    darkest = brightness;
                    item.fillEnd = color;
                    item.fillTo = item.polygon.at( i );
                }
            }
        }
        item.edge = face.edge;
        item.edgeWidth = face.edgeWidth;
        m_items.emplace_back( std::move( item ) );
    }
}


void Scene3D::Add( const Vector3 & _modelPoint, std::function< void() > _draw )
{
    Item item;
    item.depth = World( _modelPoint ).DotProd( viewer ) + 0.5; // a hair above the face it sits on
    item.custom = std::move( _draw );
    m_items.emplace_back( std::move( item ) );
}


void Scene3D::AddLast( std::function< void() > _draw )
{
    Item item;
    item.custom = std::move( _draw );
    m_lastItems.emplace_back( std::move( item ) );
}


void Scene3D::Draw( const NanoVGRenderer::Frame & _frame )
{
    std::ranges::stable_sort( m_items, []( const Item & _a, const Item & _b ) { return _a.depth < _b.depth; } );
    const auto draw{ [ & ]( const Item & _item ) {
            if( _item.custom ) {
                _item.custom();
                return;
            }
            if( _item.shaded )
                _frame.FillPolygon( _item.polygon, _item.fillFrom, _item.fill, _item.fillTo, _item.fillEnd );
            else
                _frame.FillPolygon( _item.polygon, _item.fill );
            if( _item.edge.a > 0 )
                _frame.StrokePolygon( _item.polygon, _item.edge, _item.edgeWidth );
        } };
    for( const auto & item : m_items )
        draw( item );
    for( const auto & item : m_lastItems )
        draw( item );
    m_items.clear();
    m_lastItems.clear();
}

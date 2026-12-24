#include "MeshBatch.h"

#include "external/glew/glew.h"


namespace
{
    constexpr const char * vertex{ R"(
        layout( location = 0 ) in vec2 aPosition;
        layout( location = 1 ) in vec4 aColor;
        uniform vec2 uScreen;
        out vec4 vColor;
        void main() {
            vColor = aColor;
            gl_Position = vec4( ( aPosition / uScreen * 2.0 - 1.0 ) * vec2( 1.0, -1.0 ), 0.0, 1.0 );
        }
    )" };

    constexpr const char * fragment{ R"(
        in vec4 vColor;
        out vec4 oColor;
        void main() {
            oColor = vColor;
        }
    )" };

    const Vector3 viewer{ Vector3::Viewer() };
    const Vector3 toViewer{ viewer.Normalized() };
    constexpr double flatExtent{ 3.5 };
}


MeshBatch::Pose MeshBatch::Pose::Flying( const Vector & _origin, const double _heading, const double _roll, const double _scale )
{
    const auto forward{ Vector::From( _heading, _scale ) }, across{ Vector::From( _heading + Maths::PiHalf, _scale ) };
    const auto c{ std::cos( _roll ) }, s{ std::sin( _roll ) };
    return { _origin, { forward.u, forward.v, 0 }, { across.u * c, across.v * c, s * _scale }, { -across.u * s, -across.v * s, c * _scale } };
}


MeshBatch::Pose MeshBatch::Pose::Tumbling( const Vector & _origin, const double _yaw, const double _pitch, const double _scale )
{
    const auto turned{ [ & ]( const Vector3 & _axis ) { return _axis.RotatedY( _yaw ).RotatedX( _pitch ) * _scale; } };
    return { _origin, turned( { 1, 0, 0 } ), turned( { 0, 1, 0 } ), turned( { 0, 0, 1 } ) };
}


MeshBatch::MeshBatch( const double _pixel )
    : m_program{ "meshes", vertex, fragment }
    , m_pixel{ _pixel }
{
    ::glGenVertexArrays( 1, &m_vertexArray );
    ::glGenBuffers( 1, &m_buffer );
    ::glGenBuffers( 1, &m_indexBuffer );
    ::glBindVertexArray( m_vertexArray );
    ::glBindBuffer( GL_ARRAY_BUFFER, m_buffer );
    ::glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, m_indexBuffer ); // kept by the vertex array
    ::glEnableVertexAttribArray( 0 );
    ::glVertexAttribPointer( 0, 2, GL_FLOAT, GL_FALSE, sizeof( Vertex ), nullptr );
    ::glEnableVertexAttribArray( 1 );
    ::glVertexAttribPointer( 1, 4, GL_FLOAT, GL_FALSE, sizeof( Vertex ), reinterpret_cast< const void * >( 2 * sizeof( float ) ) );
    ::glBindVertexArray( 0 );
    ::glBindBuffer( GL_ARRAY_BUFFER, 0 );
}


MeshBatch::~MeshBatch()
{
    ::glDeleteBuffers( 1, &m_indexBuffer );
    ::glDeleteBuffers( 1, &m_buffer );
    ::glDeleteVertexArrays( 1, &m_vertexArray );
}


void MeshBatch::Add( const Mesh3D & _mesh, const Pose & _pose, const std::vector< LightField::Light > & _lights, const std::span< const Paint > _paints, const Tint & _tint )
{
    m_points.clear();
    for( const auto & point : _mesh.vertices )
        m_points.emplace_back( _pose.Turned( point ) );

    m_visible.clear();
    for( const auto & face : _mesh.faces ) {
        const auto normal{ Mesh3D::Normal( m_points, face.corners ) };
        const auto length{ std::sqrt( normal.DotProd( normal ) ) };
        if( length < 1e-9 || normal.DotProd( viewer ) <= 0.001 * length ) // turned away
            continue;
        const auto middle{ Mesh3D::Middle( m_points, face.corners ) };
        m_visible.emplace_back( Visible{ &face, normal * ( 1 / length ), middle, middle.DotProd( viewer ) } );
    }
    std::ranges::sort( m_visible, []( const Visible & _a, const Visible & _b ) { return _a.depth < _b.depth; } );

    for( const auto & [ face, normal, middle, depth ] : m_visible ) {
        const auto painted{ face->paint > 0 && static_cast< size_t >( face->paint ) <= _paints.size() };
        const auto & color{ painted ? _paints[ static_cast< size_t >( face->paint ) - 1 ].color : face->color };
        const auto glow{ painted ? _paints[ static_cast< size_t >( face->paint ) - 1 ].glow : face->glow };
        if( color.a <= 0 )
            continue;
        const auto hot{ 0.45 + 0.55 * normal.DotProd( toViewer ) }; // even red-hot, it keeps its shape
        double extent{ 0.001 };
        for( const auto corner : face->corners ) {
            const auto path{ m_points.at( static_cast< size_t >( corner ) ) - middle };
            extent = std::max( extent, path.DotProd( path ) );
        }
        extent = std::sqrt( extent );
        const auto shade{ [ & ]( const Vector3 & _point, const Vector3 & _normal ) {
                const auto shaded{ Mesh3D::Shade( color, glow, { _pose.origin.u + _point.x, _pose.origin.v + _point.y, _point.z }, _normal, _lights ) };
                const auto grazing{ 1 - std::max( _normal.DotProd( toViewer ), 0.0 ) };
                const auto sheen{ 0.42 * grazing * grazing * grazing * ( 1 - glow ) }; // the sky on its edges, cuts it out of the dark
                return Color_d{ ( shaded.r + sheen * 0.55 ) * _tint.dim + _tint.glow.r * hot, ( shaded.g + sheen * 0.75 ) * _tint.dim + _tint.glow.g * hot,
                    ( shaded.b + sheen ) * _tint.dim + _tint.glow.b * hot, color.a * _tint.alpha };
            } };
        const auto flat{ extent < flatExtent || glow >= 1 }; // too small for a gradient to be seen
        const auto single{ flat ? shade( middle, normal ) : Color_d{} };
        m_corners.clear();
        for( const auto corner : face->corners ) {
            const auto & point{ m_points.at( static_cast< size_t >( corner ) ) };
            const auto place{ _pose.origin + point.Oblique() };
            if( !m_corners.empty() && ( ( place - m_corners.back().position ).DistanceSquared() < 1e-4 || ( place - m_corners.front().position ).DistanceSquared() < 1e-4 ) )
                continue; // the tip of a cone
            // slightly domed, so that the light slides over it:
            m_corners.emplace_back( Corner{ place, flat ? single : shade( point, ( normal + ( point - middle ) * ( 0.45 / extent ) ).Normalized() ) } );
        }
        _AddPolygon( m_corners );
        if( face->edge.a > 0 )
            for( size_t i{ 0 }; i < m_corners.size(); i++ )
                _AddLine( m_corners.at( i ).position, m_corners.at( ( i + 1 ) % m_corners.size() ).position, face->edge, face->edgeWidth );
    }
}


void MeshBatch::_Emit( const Vector & _position, const Color_d & _color, const double _alpha )
{
    const auto alpha{ _color.a * _alpha };
    m_vertices.emplace_back( Vertex{ static_cast< float >( _position.u ), static_cast< float >( _position.v ),
        static_cast< float >( _color.r * alpha ), static_cast< float >( _color.g * alpha ), static_cast< float >( _color.b * alpha ), static_cast< float >( alpha ) } );
}


void MeshBatch::_AddPolygon( const std::vector< Corner > & _corners )
{
    const auto count{ _corners.size() };
    if( count < 3 )
        return;
    double area{ 0 };
    for( size_t i{ 0 }; i < count; i++ ) {
        const auto & a{ _corners.at( i ).position };
        const auto & b{ _corners.at( ( i + 1 ) % count ).position };
        area += a.u * b.v - b.u * a.v;
    }
    const auto side{ area > 0 ? 1.0 : -1.0 };
    const auto normal{ [ & ]( const Vector & _a, const Vector & _b ) {
            const auto path{ _b - _a };
            const auto length{ std::max( path.Distance(), 1e-6 ) };
            return Vector{ path.v / length * side, -path.u / length * side };
        } };
    const auto first{ static_cast< unsigned int >( m_vertices.size() ) };
    const auto corner{ [ & ]( const size_t _i ) { return first + static_cast< unsigned int >( _i % count ) * 2; } }; // then its border
    for( size_t i{ 0 }; i < count; i++ ) {
        const auto & [ position, color ]{ _corners.at( i ) };
        const auto before{ normal( _corners.at( ( i + count - 1 ) % count ).position, position ) };
        const auto after{ normal( position, _corners.at( ( i + 1 ) % count ).position ) };
        const auto outward{ ( before + after ) * ( 1.0 / std::max( 1 + before.u * after.u + before.v * after.v, 0.35 ) ) }; // the sharp corners are cut
        // grown a little, so that no gap shows between two faces, then a smooth border:
        _Emit( position + outward * ( 0.35 * m_pixel ), color, 1 );
        _Emit( position + outward * ( 1.35 * m_pixel ), color, 0 );
    }
    for( size_t i{ 1 }; i + 1 < count; i++ )
        m_indices.insert( m_indices.end(), { corner( 0 ), corner( i ), corner( i + 1 ) } );
    for( size_t i{ 0 }; i < count; i++ )
        m_indices.insert( m_indices.end(), { corner( i ), corner( i + 1 ), corner( i ) + 1, corner( i + 1 ), corner( i ) + 1, corner( i + 1 ) + 1 } );
}


void MeshBatch::_AddLine( const Vector & _a, const Vector & _b, const Color_d & _color, const double _width )
{
    const auto path{ _b - _a };
    const auto length{ path.Distance() };
    if( length < 1e-3 )
        return;
    const Vector across{ -path.v / length, path.u / length };
    const auto core{ std::max( _width * 0.5 - m_pixel * 0.5, 0.0 ) }, border{ core + m_pixel };
    const auto first{ static_cast< unsigned int >( m_vertices.size() ) };
    for( const auto & [ offset, alpha ] : std::array< std::pair< double, double >, 4 >{ { { -border, 0 }, { -core, 1 }, { core, 1 }, { border, 0 } } } ) {
        _Emit( _a + across * offset, _color, alpha );
        _Emit( _b + across * offset, _color, alpha );
    }
    for( unsigned int band{ first }; band < first + 6; band += 2 )
        m_indices.insert( m_indices.end(), { band, band + 1, band + 2, band + 1, band + 2, band + 3 } );
}


void MeshBatch::Flush( const Vector & _screen )
{
    if( m_vertices.empty() )
        return;
    Gpu::SetState( Gpu::eBlend::premultiplied );
    m_program.Use();
    m_program.Set( "uScreen", _screen );
    ::glBindVertexArray( m_vertexArray );
    ::glBindBuffer( GL_ARRAY_BUFFER, m_buffer );
    ::glBufferData( GL_ARRAY_BUFFER, static_cast< GLsizeiptr >( m_vertices.size() * sizeof( Vertex ) ), m_vertices.data(), GL_STREAM_DRAW );
    ::glBufferData( GL_ELEMENT_ARRAY_BUFFER, static_cast< GLsizeiptr >( m_indices.size() * sizeof( unsigned int ) ), m_indices.data(), GL_STREAM_DRAW );
    ::glDrawElements( GL_TRIANGLES, static_cast< GLsizei >( m_indices.size() ), GL_UNSIGNED_INT, nullptr );
    ::glBindBuffer( GL_ARRAY_BUFFER, 0 );
    ::glBindVertexArray( 0 );
    ::glUseProgram( 0 );
    m_vertices.clear();
    m_indices.clear();
}

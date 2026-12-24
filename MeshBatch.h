#pragma once

#include "Gpu.h"
#include "Mesh3D.h"


// --------------
// The small solids (hulls, mines, bonuses...) in one draw call: hundreds of them with their faces shaded at every corner cost less than
// a single boss drawn face by face with NanoVG. Same fake 3D as Scene3D: oblique projection, back faces culled, far to near
// inside an object; the objects are drawn in the order they are added. Logical coordinates.
class MeshBatch
{
public:
    explicit MeshBatch( const double _pixel ); // size of a physical pixel in logical units: the width of the smooth borders
    ~MeshBatch();
    MeshBatch( const MeshBatch & ) = delete;
    MeshBatch & operator = ( const MeshBatch & ) = delete;

public:
    struct Pose // where the model stands and where its axes point
    {
        Vector origin;
        Vector3 x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 };

        static Pose Flying( const Vector & _origin, const double _heading, const double _roll, const double _scale = 1 ); // x forward, banking around it
        static Pose Tumbling( const Vector & _origin, const double _yaw, const double _pitch, const double _scale = 1 );
        Vector3 Turned( const Vector3 & _model ) const { return x * _model.x + y * _model.y + z * _model.z; }
        Vector Project( const Vector3 & _model ) const { return origin + Turned( _model ).Oblique(); }
    };
    struct Paint // what a face tagged with it (Mesh3D::Face::paint, from 1) looks like now
    {
        Color_d color;
        double glow{ 0 };
    };
    struct Tint // over the whole model: red-hot, far in the haze, fading out
    {
        double dim{ 1 };
        Color_d glow{ 0, 0, 0 }; // added
        double alpha{ 1 };
    };

    void Add( const Mesh3D & _mesh, const Pose & _pose, const std::vector< LightField::Light > & _lights, const std::span< const Paint > _paints = {}, const Tint & _tint = {} ); // a face whose color has no alpha is not there
    void SetPixel( const double _pixel ) { m_pixel = _pixel; }
    void Flush( const Vector & _screen ); // draws everything into the current target; empties the batch

private:
    struct Vertex
    {
        float x, y;
        float r, g, b, a;
    };
    struct Visible // a face turned toward the viewer
    {
        const Mesh3D::Face * face{ nullptr };
        Vector3 normal, middle;
        double depth{ 0 };
    };
    struct Corner
    {
        Vector position;
        Color_d color;
    };

    void _Emit( const Vector & _position, const Color_d & _color, const double _alpha );
    void _AddPolygon( const std::vector< Corner > & _corners );
    void _AddLine( const Vector & _a, const Vector & _b, const Color_d & _color, const double _width );

private:
    const ShaderProgram m_program;
    double m_pixel;
    unsigned int m_vertexArray{ 0 }, m_buffer{ 0 }, m_indexBuffer{ 0 };
    // reused, to avoid allocations:
    std::vector< Vertex > m_vertices;
    std::vector< unsigned int > m_indices;
    std::vector< Vector3 > m_points;
    std::vector< Visible > m_visible;
    std::vector< Corner > m_corners;
};

#include "NanoVGRenderer.h"

#include "external/glew/glew.h"
#include "external/nanovg/nanovg.h"
#include "external/nanovg/nanovg_gl.h"


namespace
{
    // floating-point on purpose: a color beyond 1 is a light, the bloom and the tone mapping take it from there (see PostProcess)
    NVGcolor ToNanoVG( const Color_d & _color )
    {
        const auto color{ _color.ToType< float >() };
        return ::nvgRGBAf( std::max( color.r, 0.0f ), std::max( color.g, 0.0f ), std::max( color.b, 0.0f ), std::clamp( color.a, 0.0f, 1.0f ) );
    }
}


// ----------------

NanoVGRenderer::NanoVGRenderer( const OpenGL & _openGL )
{
    auto context{ _openGL.MakeCurrent() };
    ::glewInit();
    m_context = ::nvgCreateGL3( NVG_ANTIALIAS /*| NVG_STENCIL_STROKES*/ );
}


NanoVGRenderer::~NanoVGRenderer()
{
    ::nvgDeleteGL3( static_cast< NVGcontext * >( m_context ) );
}


NanoVGRenderer::Frame NanoVGRenderer::CreateFrame( const View & _view, const double _zoom ) const
{
    return { _view, m_context, _zoom };
}


bool NanoVGRenderer::CreateFont( const std::string & _name, const std::string & _path ) const
{
    return ::nvgCreateFont( static_cast< NVGcontext * >( m_context ), _name.c_str(), _path.c_str() ) != -1;
}


// ----------------

NanoVGRenderer::Frame::Frame( const View & _view, void * _context, const double _zoom )
    : m_context{ _context }
{
    // logical coordinates, scaled by the viewport: the device pixel ratio drives the
    // tessellation quality so vector shapes stay crisp at any window size
    ::nvgBeginFrame( static_cast< NVGcontext * >( m_context ),
        static_cast< float >( _view.logical.width ), static_cast< float >( _view.logical.height ), static_cast< float >( _view.scale ) );
    if( _zoom != 1 )
        ::nvgScale( static_cast< NVGcontext * >( m_context ), static_cast< float >( _zoom ), static_cast< float >( _zoom ) );
}


NanoVGRenderer::Frame::~Frame()
{
    ::nvgEndFrame( static_cast< NVGcontext * >( m_context ) );
}


NanoVGRenderer::Frame::Composition::Composition( void * _context, const eType _type )
    : m_context{ _context }
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgSave( context );
    if( _type == eType::add )
        ::nvgGlobalCompositeBlendFunc( context, NVG_ONE, NVG_ONE );
}


NanoVGRenderer::Frame::Composition::~Composition()
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgRestore( context );
}


NanoVGRenderer::Frame::Composition NanoVGRenderer::Frame::SetComposition( const Composition::eType _type ) const
{
    return { m_context, _type };
}


void NanoVGRenderer::Frame::Line( const Position_d & _a, const Position_d & _b, const Color_d & _color, const double _strokeWidth ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    const auto a{ _a.ToType< float >() };
    ::nvgMoveTo( context, a.x, a.y );
    const auto b{ _b.ToType< float >() };
    ::nvgLineTo( context, b.x, b.y );
    const auto color{ ToNanoVG( _color ) };
    ::nvgStrokeColor( context, color );
    ::nvgStrokeWidth( context, static_cast< float >( _strokeWidth ) );
    ::nvgStroke( context );
}


void NanoVGRenderer::Frame::FillCircle( const Position_d & _position, const double _radius, const Color_d & _color, const bool _antialias ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    if( !_antialias )
        ::nvgShapeAntiAlias( context, 0 );
    ::nvgBeginPath( context );
    const auto position{ _position.ToType< float >() };
    ::nvgCircle( context, position.x, position.y, static_cast< float >( _radius ) );
    const auto color{ ToNanoVG( _color ) };
    ::nvgFillColor( context, color );
    ::nvgFill( context );
    if( !_antialias )
        ::nvgShapeAntiAlias( context, 1 );
}


void NanoVGRenderer::Frame::GradientCircle( const Position_d & _position, const double _radius, const Color_d & _colorInner, const Color_d & _colorOuter ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgShapeAntiAlias( context, 0 );
    ::nvgBeginPath( context );
    const auto position{ _position.ToType< float >() };
    const auto radius{ static_cast< float >( _radius ) };
    ::nvgRect( context, position.x - radius, position.y - radius, 2 * radius, 2 * radius ); // it's faster to draw a rect
    const auto colorInner{ ToNanoVG( _colorInner ) };
    const auto colorOuter{ ToNanoVG( _colorOuter ) };
    const NVGpaint gradient{ ::nvgRadialGradient( context, position.x, position.y, 0, radius, colorInner, colorOuter ) };
    ::nvgFillPaint( context, gradient );
    ::nvgFill( context );
    ::nvgShapeAntiAlias( context, 1 );
}


void NanoVGRenderer::Frame::StrokeCircle( const Position_d & _position, const double _radius, const Color_d & _color, const double _strokeWidth ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    const auto position{ _position.ToType< float >() };
    ::nvgCircle( context, position.x, position.y, static_cast< float >( _radius ) );
    const auto color{ ToNanoVG( _color ) };
    ::nvgStrokeColor( context, color );
    ::nvgStrokeWidth( context, static_cast< float >( _strokeWidth ) );
    ::nvgStroke( context );
}


void NanoVGRenderer::Frame::FillPolygon( const std::vector< Position_d > & _points, const Color_d & _color ) const
{
    if( _points.size() < 3 )
        return;
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    for( size_t i{ 0 }; i < _points.size(); i++ ) {
        const auto point{ _points.at( i ).ToType< float >() };
        if( i == 0 )
            ::nvgMoveTo( context, point.x, point.y );
        else
            ::nvgLineTo( context, point.x, point.y );
    }
    ::nvgClosePath( context );
    const auto color{ ToNanoVG( _color ) };
    ::nvgFillColor( context, color );
    ::nvgFill( context );
}


void NanoVGRenderer::Frame::FillPolygon( const std::vector< Position_d > & _points, const Position_d & _a, const Color_d & _colorA, const Position_d & _b, const Color_d & _colorB ) const
{
    if( _points.size() < 3 )
        return;
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    for( size_t i{ 0 }; i < _points.size(); i++ ) {
        const auto point{ _points.at( i ).ToType< float >() };
        if( i == 0 )
            ::nvgMoveTo( context, point.x, point.y );
        else
            ::nvgLineTo( context, point.x, point.y );
    }
    ::nvgClosePath( context );
    const auto a{ _a.ToType< float >() }, b{ _b.ToType< float >() };
    ::nvgFillPaint( context, ::nvgLinearGradient( context, a.x, a.y, b.x, b.y, ToNanoVG( _colorA ), ToNanoVG( _colorB ) ) );
    ::nvgFill( context );
}


void NanoVGRenderer::Frame::StrokePolygon( const std::vector< Position_d > & _points, const Color_d & _color, const double _strokeWidth ) const
{
    if( _points.size() < 3 )
        return;
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgSave( context );
    ::nvgBeginPath( context );
    for( size_t i{ 0 }; i < _points.size(); i++ ) {
        const auto point{ _points.at( i ).ToType< float >() };
        if( i == 0 )
            ::nvgMoveTo( context, point.x, point.y );
        else
            ::nvgLineTo( context, point.x, point.y );
    }
    ::nvgClosePath( context );
    const auto color{ ToNanoVG( _color ) };
    ::nvgStrokeColor( context, color );
    ::nvgStrokeWidth( context, static_cast< float >( _strokeWidth ) );
    ::nvgLineJoin( context, NVG_ROUND );
    ::nvgStroke( context );
    ::nvgRestore( context );
}


void NanoVGRenderer::Frame::StrokePolyline( const std::vector< Position_d > & _points, const Color_d & _color, const double _strokeWidth ) const
{
    if( _points.size() < 2 )
        return;
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgSave( context );
    ::nvgBeginPath( context );
    for( size_t i{ 0 }; i < _points.size(); i++ ) {
        const auto point{ _points.at( i ).ToType< float >() };
        if( i == 0 )
            ::nvgMoveTo( context, point.x, point.y );
        else
            ::nvgLineTo( context, point.x, point.y );
    }
    const auto color{ ToNanoVG( _color ) };
    ::nvgStrokeColor( context, color );
    ::nvgStrokeWidth( context, static_cast< float >( _strokeWidth ) );
    ::nvgLineJoin( context, NVG_ROUND );
    ::nvgLineCap( context, NVG_ROUND );
    ::nvgStroke( context );
    ::nvgRestore( context );
}


void NanoVGRenderer::Frame::FillArc( const Position_d & _position, const double _radius, const double _angleA, const double _angleB, const Color_d & _color, const bool _clockWise ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    const auto position{ _position.ToType< float >() };
    ::nvgArc( context, position.x, position.y, static_cast< float >( _radius ), static_cast< float >( _angleA ), static_cast< float >( _angleB ), _clockWise ? NVG_CW : NVG_CCW );
    const auto color{ ToNanoVG( _color ) };
    ::nvgFillColor( context, color );
    ::nvgFill( context );
}


void NanoVGRenderer::Frame::StrokeArc( const Position_d & _position, const double _radius, const double _angleA, const double _angleB, const Color_d & _color, const double _strokeWidth, const bool _clockWise ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    const auto position{ _position.ToType< float >() };
    ::nvgArc( context, position.x, position.y, static_cast< float >( _radius ), static_cast< float >( _angleA ), static_cast< float >( _angleB ), _clockWise ? NVG_CW : NVG_CCW );
    const auto color{ ToNanoVG( _color ) };
    ::nvgStrokeColor( context, color );
    ::nvgStrokeWidth( context, static_cast< float >( _strokeWidth ) );
    ::nvgStroke( context );
}


void NanoVGRenderer::Frame::FillRectangle( const Position_d & _a, const Position_d & _b, const Color_d & _color, const double _borderRadius ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    const auto a{ _a.ToType< float >() };
    const auto d{ ( Vector::From( _b ) - Vector::From( _a ) ).ToFloat() };
    if( _borderRadius != 0 )
        ::nvgRoundedRect( context, a.x, a.y, d.u, d.v, static_cast< float >( _borderRadius ) );
    else
        ::nvgRect( context, a.x, a.y, d.u, d.v );
    const auto color{ ToNanoVG( _color ) };
    ::nvgFillColor( context, color );
    ::nvgFill( context );
}


void NanoVGRenderer::Frame::GradientRectangle( const Position_d & _a, const Position_d & _b, const Color_d & _colorTop, const Color_d & _colorBottom, const double _borderRadius ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    const auto a{ _a.ToType< float >() };
    const auto d{ ( Vector::From( _b ) - Vector::From( _a ) ).ToFloat() };
    if( _borderRadius != 0 )
        ::nvgRoundedRect( context, a.x, a.y, d.u, d.v, static_cast< float >( _borderRadius ) );
    else
        ::nvgRect( context, a.x, a.y, d.u, d.v );
    const auto colorTop{ ToNanoVG( _colorTop ) };
    const auto colorBottom{ ToNanoVG( _colorBottom ) };
    const NVGpaint gradient{ ::nvgLinearGradient( context, a.x, a.y, a.x, a.y + d.v,
        colorTop, colorBottom ) };
    ::nvgFillPaint( context, gradient );
    ::nvgFill( context );
}


void NanoVGRenderer::Frame::StrokeRectangle( const Position_d & _a, const Position_d & _b, const Color_d & _color, const double _strokeWidth, const double _borderRadius ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgBeginPath( context );
    const auto a{ _a.ToType< float >() };
    const auto d{ ( Vector::From( _b ) - Vector::From( _a ) ).ToFloat() };
    if( _borderRadius != 0 )
        ::nvgRoundedRect( context, a.x, a.y, d.u, d.v, static_cast< float >( _borderRadius ) );
    else
        ::nvgRect( context, a.x, a.y, d.u, d.v );
    const auto color{ ToNanoVG( _color ) };
    ::nvgStrokeColor( context, color );
    ::nvgStrokeWidth( context, static_cast< float >( _strokeWidth ) );
    ::nvgStroke( context );
}


double NanoVGRenderer::Frame::TextWidth( const std::string & _fontName, const double _size, const std::string & _text, const double _letterSpacing ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgFontSize( context, static_cast< float >( _size ) );
    ::nvgFontFace( context, _fontName.c_str() );
    ::nvgTextLetterSpacing( context, static_cast< float >( _letterSpacing ) );
    float bounds[ 4 ];
    ::nvgTextBounds( context, 0, 0, _text.c_str(), nullptr, bounds );
    return bounds[ 2 ] - bounds[ 0 ] - _letterSpacing; // no spacing after the last letter
}


void NanoVGRenderer::Frame::Text( const Position_d & _position, const std::string & _fontName, const double _size, const std::string & _text, const Color_d & _color, const eTextAlign _textAlign, const double _letterSpacing ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgFontSize( context, static_cast< float >( _size ) );
    ::nvgFontFace( context, _fontName.c_str() );
    ::nvgTextLetterSpacing( context, static_cast< float >( _letterSpacing ) );
    static const std::unordered_map< eTextAlign, int > textAligns{
        { eTextAlign::topLeft, NVG_ALIGN_TOP | NVG_ALIGN_LEFT },
        { eTextAlign::topRight, NVG_ALIGN_TOP | NVG_ALIGN_RIGHT },
        { eTextAlign::bottomLeft, NVG_ALIGN_BOTTOM | NVG_ALIGN_LEFT },
        { eTextAlign::bottomRight, NVG_ALIGN_BOTTOM | NVG_ALIGN_RIGHT },
        { eTextAlign::center, NVG_ALIGN_MIDDLE | NVG_ALIGN_CENTER },
    };
    ::nvgTextAlign( context, textAligns.find( _textAlign )->second );
    const auto color{ ToNanoVG( _color ) };
    ::nvgFillColor( context, color );
    const auto position{ _position.ToType< float >() };
    ::nvgText( context, position.x, position.y, _text.c_str(), 0 );
}


void NanoVGRenderer::Frame::TextOn( const Position_d & _origin, const Vector & _x, const Vector & _y, const std::string & _fontName, const double _size, const std::string & _text, const Color_d & _color ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    const auto origin{ _origin.ToType< float >() };
    const auto x{ _x.ToFloat() }, y{ _y.ToFloat() };
    ::nvgSave( context );
    ::nvgTransform( context, x.u, x.v, y.u, y.v, origin.x, origin.y );
    Text( {}, _fontName, _size, _text, _color, eTextAlign::center );
    ::nvgRestore( context );
}


void NanoVGRenderer::Frame::Reflect( const Position_d & _position, const double _radius, const Color_d & _color, const double _reflectAngle, const double _animation ) const
{
    auto context{ static_cast< NVGcontext * >( m_context ) };
    ::nvgSave( context );
    ::nvgBeginPath( context );
    const double sinAnim{ ( std::sin( _animation + Maths::PiHalf ) + 1 ) * 0.5 };
    const auto yPos1{ static_cast< float >( std::sin( _animation - sinAnim ) * _radius * 1.33 ) };
    const auto yPos2{ static_cast< float >( std::sin( _animation + sinAnim ) * _radius * 1.33 ) };
    const auto position{ _position.ToType< float >() };
    const auto radius{ static_cast< float >( _radius ) };
    const auto iRadius{ radius * 0.75f };
    ::nvgTranslate( context, position.x, position.y );
    ::nvgRotate( context, static_cast< float >( _reflectAngle ) );
    ::nvgTranslate( context, -position.x, -position.y );
    ::nvgMoveTo( context,   position.x - radius, position.y );
    ::nvgBezierTo( context, position.x - iRadius, position.y + yPos1,
                            position.x + iRadius, position.y + yPos1,
                            position.x + radius, position.y );
    ::nvgBezierTo( context, position.x + iRadius, position.y + yPos2,
                            position.x - iRadius, position.y + yPos2,
                            position.x - radius, position.y );
    ::nvgClosePath( context );
    const auto sinAnim90{ sinAnim * 0.9 };
    ::nvgFillColor( context, ToNanoVG( { _color.r + ( 1 - _color.r ) * sinAnim90, _color.g + ( 1 - _color.g ) * sinAnim90, _color.b + ( 1 - _color.b ) * sinAnim90, 0.78 * ( sinAnim90 + 0.1 ) } ) );
    ::nvgFill( context );
    ::nvgRestore( context );
}
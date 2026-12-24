#include "Graphics.h"


namespace
{
    constexpr double tooSlowMilliseconds{ 13 }; // out of the 16.7 of a frame
    constexpr int tooSlowFrames{ 90 };          // in a row
}


Graphics::Graphics( const NanoVGRenderer & _nanoVG, const View & _view, const eQuality _quality )
    : m_nanoVG{ _nanoVG }
    , m_view{ _view }
    , m_automatic{ _quality == eQuality::automatic }
    , m_low{ _quality == eQuality::low }
    , m_meshes{ static_cast< double >( _view.logical.height ) / _view.physical.height }
    , m_passes{ new Passes{ Backdrop{ _view.physical, !m_low }, PostProcess{ _view.physical, !m_low } } }
{}


void Graphics::SetZoom( const double _zoom )
{
    m_zoom = _zoom;
    m_meshes.SetPixel( static_cast< double >( m_view.logical.height ) / m_view.physical.height / _zoom );
}


void Graphics::BeginFrame()
{
    SetZoom( 1 );
    m_timer.Begin();
}


void Graphics::EndFrame()
{
    m_timer.End();
    if( !m_automatic || m_low )
        return;
    m_slowFrames = m_timer.Milliseconds() > tooSlowMilliseconds ? m_slowFrames + 1 : 0;
    if( m_slowFrames < tooSlowFrames )
        return;
    m_low = true;
    m_passes.reset( new Passes{ Backdrop{ m_view.physical, false }, PostProcess{ m_view.physical, false } } );
}

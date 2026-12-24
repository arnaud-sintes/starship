#pragma once

#include "Backdrop.h"
#include "EnergyShield.h"
#include "MeshBatch.h"
#include "NanoVGRenderer.h"
#include "PostProcess.h"
#include "SpriteBatch.h"


// --------------
// The GPU toolbox handed to whatever draws a frame: the vector renderer, the shader passes and the time they take.
// Falls back by itself to the low quality when the GPU cannot follow (unless a quality was asked for).
class Graphics
{
public:
    enum class eQuality
    {
        automatic, // high, then low if needed
        high,
        low,       // smaller gas, no shadows, less noise: for the integrated GPUs
    };

    // the OpenGL context must be current, for the constructor and the destructor included
    Graphics( const NanoVGRenderer & _nanoVG, const View & _view, const eQuality _quality );

public:
    void SetZoom( const double _zoom ); // of everything drawn from now on: the screen shows less of the world, larger
    NanoVGRenderer::Frame CreateFrame() const { return m_nanoVG.CreateFrame( m_view, m_zoom ); } // draws into the current target when it goes out of scope
    Vector Screen() const { return Vector{ static_cast< double >( m_view.logical.width ), static_cast< double >( m_view.logical.height ) } * ( 1 / m_zoom ); }
    const Dimension_ui & Physical() const { return m_view.physical; }
    const Backdrop & GetBackdrop() const { return m_passes->backdrop; }
    const EnergyShield & GetEnergyShield() const { return m_energyShield; }
    const PostProcess & GetPostProcess() const { return m_passes->postProcess; }
    SpriteBatch & Sprites() { return m_sprites; }
    MeshBatch & Meshes() { return m_meshes; }

    void BeginFrame();
    void EndFrame();
    double GpuMilliseconds() const { return m_timer.Milliseconds(); }
    bool LowQuality() const { return m_low; }

private:
    struct Passes // what depends on the quality
    {
        Backdrop backdrop;
        PostProcess postProcess;
    };

private:
    const NanoVGRenderer & m_nanoVG;
    const View & m_view;
    const bool m_automatic;
    bool m_low;
    int m_slowFrames{ 0 };
    double m_zoom{ 1 };
    SpriteBatch m_sprites;
    MeshBatch m_meshes;
    const EnergyShield m_energyShield;
    std::unique_ptr< Passes > m_passes;
    GpuTimer m_timer;
};

#pragma once

#include "Gpu.h"


// --------------
// From the light of the scene to the picture on the screen: the scene is drawn into floating-point targets, then bent (shockwaves,
// gravity lens, heat), bloomed, exposed and graded like a film. The HUD and the cursor are drawn afterwards, untouched by all this.
class PostProcess
{
public:
    explicit PostProcess( const Dimension_ui & _physical, const bool _detailed );

public:
    struct Shockwave
    {
        Vector position;
        double radius{ 0 };
        double width{ 0 };
        double strength{ 0 }; // push at its crest, in logical units
    };
    struct Heat // shimmering air behind an engine
    {
        Vector position;
        double angle{ 0 };
        double length{ 0 };
        double strength{ 0 };
    };
    struct Lens // a gravity lens: what is behind goes around it
    {
        Vector position;
        double radius{ 0 }; // of the ring where the light turns around; 0: none
    };
    struct Look
    {
        Vector screen;            // logical dimension
        double seconds{ 0 };
        Vector shake;             // of the camera, in logical units
        double zoom{ 1 };
        double aberration{ 0 };   // the colors splitting toward the borders
        double exposure{ 1 };
        double bloom{ 1 };
        double vignette{ 0.35 };
        double saturation{ 1.08 };
        double bars{ 0 };         // [ 0, 1 ] cinema bars
        double danger{ 0 };       // [ 0, 1 ] the borders turning red
        Color_d flash{ 1, 1, 1, 0 }; // covers the picture, alpha: how much
        Color_d shadows{ 0, 0, 0 };  // tint of the dark areas
        Color_d highlights{ 1, 1, 1 };
        std::vector< Shockwave > shockwaves;
        std::vector< Heat > heats;
    };
    static constexpr size_t maxShockwaves{ 12 }, maxHeats{ 8 };

    void BeginBackground() const;                                        // what the gravity lens bends: gas, stars, planets
    void BeginScene( const Vector & _screen, const Lens & _lens ) const; // the background is there, everything else comes on top
    void Finish( const Look & _look, const Dimension_ui & _physical ) const; // into the back buffer

private:
    const ShaderProgram m_lens, m_shrink, m_spread, m_develop;
    const RenderTarget m_background, m_scene;
    std::vector< std::unique_ptr< RenderTarget > > m_blooms; // each one half the size of the previous one
};

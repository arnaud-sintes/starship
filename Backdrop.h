#pragma once

#include "LightField.h"


// --------------
// The living universe behind the action, entirely made by shaders: sheets of interstellar gas that the lights of the battle illuminate
// (the strange attractors casting their shadows through it), and the attractors themselves, dark planets lit by whatever burns near them.
class Backdrop
{
public:
    explicit Backdrop( const Dimension_ui & _physical, const bool _detailed );

public:
    // the colors of a place: gas, star light. Blended progressively when it changes
    struct Mood
    {
        Color_d gasDeep, gasBody, gasVeil;
        Color_d sun;
        double glare{ 0 };  // of the sun, out of the screen, in the gas
        double shafts{ 0 }; // its rays through the gas, cut by the planets
    };

    struct Planet
    {
        Vector position; // screen space
        double radius{ 0 };
        double pull{ 0 };   // [ 0, 1 ] how strongly it holds the ship: its atmosphere lights up
        double damage{ 0 }; // [ 0, 1 ] its crust cracks open
        double seed{ 0 };
    };

    struct Landmark // Stellis Secura, the planet of the story, far behind everything
    {
        Vector position; // screen space
        double radius{ 0 };
        double presence{ 0 }; // [ 0, 1 ]
    };

    struct Scene
    {
        Vector screen;  // logical dimension
        Vector travel;  // world position of the middle of the screen, for the parallax
        double seconds{ 0 };
        double closeness{ 1 };  // size of the gas compared to the world: what is far does not grow as much as the world with the zoom
        Vector heading;         // of a jump,
        double stretch{ 0 };    // [ 0, 1 ] and how much its speed stretches everything along it
        Landmark landmark;
        Mood mood;
        const LightField & lights;
        const std::vector< Planet > & planets;
    };

    void PrepareGas( const Scene & _scene ) const; // into its own, smaller, target
    void DrawGas() const;                          // the prepared gas, over the whole current target
    void DrawPlanets( const Scene & _scene ) const;

private:
    static constexpr size_t m_maxWells{ 40 };
    static constexpr size_t m_maxShadows{ 14 };

    const bool m_detailed;
    const ShaderProgram m_gas, m_copy, m_planet;
    const RenderTarget m_gasTarget;
};

#pragma once

#include "Effects.h"
#include "Graphics.h"
#include "Hulls.h"
#include "Items.h"
#include "Scenery.h"
#include "StarField.h"
#include "World.h"


// --------------
// Draws the world: gathers the lights of the frame, then goes through the passes - the living backdrop (gas, stars, planets), the
// smoke and the engines, the bosses and the rings (NanoVG), the small solids (hulls, mines, bonuses), the beams and the sparks - and develops the whole picture. Read-only over the
// simulation; everything is culled against the rectangle the camera sees (centered on the ship, except when the staging moves it).
class SceneRenderer
{
public:
    SceneRenderer( const Dimension_ui & _screenDimension );

public:
    // the pace of the game (1, less in slow motion), and where the picture stands between two ticks, [ 0, 1 [ (0 at full speed)
    struct Moment
    {
        double pace{ 1 };
        double subTick{ 0 };
    };
    // what the camera does, and what a jump does to the picture (see Staging); nothing by default
    struct Shot
    {
        double zoom{ 1 };
        Vector offset;      // of the middle of the picture, from the ship, in the world
        bool ship{ true };  // false: it is on the turntable of the hangar, see DrawShowcase
        double thrust{ 0 }; // [ 0, 1 ] its engine pushed by the jump
        double speed{ 0 };  // [ 0, 1 ] of the jump: the sky stretches
        double tunnel{ 0 }; // [ 0, 1 ] 1: nothing but the light rushing by
        double travel{ 0 }; // how far the jump has already taken the ship and the camera
        double tremor{ 0 };
        double flash{ 0 };
    };
    using Foreground = std::function< void( const NanoVGRenderer::Frame & ) >;

    void DrawBackdrop( const World & _world, Graphics & _graphics, const Foreground & _foreground = {} ); // gas and stars only (title, briefings); the foreground is lit and developed with them
    void Draw( const World & _world, const Effects & _effects, Graphics & _graphics, const Moment & _moment, const Shot & _shot );
    void Arrive( const World & _world ); // at the end of a jump: it is another place, with its own colors
    void DrawShowcase( const World & _world, Graphics & _graphics, const Vector & _center, const double _scale, const double _toFlight = 0 ); // the ship alone, large and turning, over what is already on the screen; _toFlight: [ 0, 1 ] from the turntable to its real heading

private:
    struct Mood
    {
        Backdrop::Mood backdrop;
        Color_d shadows, highlights; // color grade
    };
    static Mood _MoodOf( const World & _world );
    void _UpdateMood( const World & _world );
    void _DrawBackground( const World & _world, Graphics & _graphics, const Vector & _travel, const Vector & _motion, const Shot & _shot, const bool _scenery );

    bool _Visible( const Vector & _worldPosition, const double _radius ) const;
    void _CollectPlanets( const World & _world, const Vector & _translation );
    void _GatherLights( const World & _world, const Effects & _effects, const Vector & _translation, const double _subTick );
    void _AddSmoke( const World & _world, const Effects & _effects, SpriteBatch & _sprites, const Vector & _translation, const double _subTick ); // and the debris, the embers, the dust
    void _AddPlumes( const Rocket & _rocket, const Hulls::eKind _kind, SpriteBatch & _sprites, const Vector & _translation ) const;
    void _AddModels( const World & _world, const Effects & _effects, MeshBatch & _meshes, const Vector & _translation, const double _subTick ); // everything small and solid
    void _AddBeams( const World & _world, const Effects & _effects, SpriteBatch & _sprites, const Vector & _translation, const double _subTick ); // and the slugs, the sparks, the flares
    void _DrawEntities( const World & _world, const NanoVGRenderer::Frame & _frame, const Vector & _translation, const double _subTick );
    void _DrawWarden( const Enemy & _enemy, const NanoVGRenderer::Frame & _frame, const Vector & _translation );
    void _DrawForeman( const Enemy & _enemy, const NanoVGRenderer::Frame & _frame, const Vector & _translation );
    void _DrawSingularity( const World & _world, const NanoVGRenderer::Frame & _frame, const Vector & _translation );
    void _DrawWreck( const World::Wreck & _wreck, const NanoVGRenderer::Frame & _frame, const Vector & _translation );
    void _AddTunnel( SpriteBatch & _sprites, const Shot & _shot ) const; // the light rushing by during a jump
    PostProcess::Look _Look( const World & _world, const Effects & _effects, const Vector & _translation, const double _subTick, const Shot & _shot ) const;

private:
    // of the frame being drawn:
    Vector m_screen;       // its dimension: less than the logical one when the camera closes in
    Vector m_screenCenter;
    Vector m_camera;       // what stands in the middle of it, in the world
    Vector m_lastOffset;   // of the camera from the ship, during the previous one
    Vector m_shipPlace;    // where the ship is on it
    Rocket m_ship{};       // the ship as it is drawn
    bool m_shipVisible{ true };
    bool m_targeting{ true }; // the line to the closest enemy: not during a show
    Vector m_heading;      // of the ship
    Vector m_journey;      // how far the jumps have taken the player: the sky is not the same any more
    Scenery m_scenery;
    Scenery::View m_sceneryView;
    int m_place{ -1 };     // progress of the mission it is the place of: the next one is only seen after the jump
    StarField m_starField;
    LightField m_lights;
    Hulls m_hulls;
    Items m_items;
    std::vector< Backdrop::Planet > m_planets; // reused each frame
    std::optional< Mood > m_mood;
    double m_seconds{ 0 };
    double m_decoyPing{ 0 };
    double m_showcaseAngle{ -Maths::PiHalf };
    double m_singularityAnim{ 0 };
    double m_singularityDust{ 0 }; // cycle phase of the star dust being sucked in
    double m_foremanAnim{ 0 };
    double m_foremanOpen{ 0 }; // armor petals of the rear core: 0 closed .. 1 open
    double m_foremanCoreSpin{ 0 }; // angle of the thin rings around the rear core: turns faster as it warms up and opens
    double m_wardenAnim{ 0 };
};

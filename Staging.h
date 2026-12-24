#pragma once

#include "SceneRenderer.h"


// --------------
// The direction of the show, in real time: where the camera goes (see SceneRenderer::Shot), the jumps between two missions, the entrance
// of the bosses, and the slow motions. While the player fights, the camera is strictly still: the ship in the middle, no zoom.
// Watches the world, never touches it: Game freezes it during the jumps and the entrances, and spaces its ticks out for the slow motions.
class Staging
{
public:
    void Cut( const World & _world );       // a new world: the camera starts close to the ship and pulls back during the briefing
    void Depart( const bool _fromHangar );  // a jump begins
    void Arrive();                          // it is over (or skipped): same as Cut, wherever it leads
    void Reveal();                          // the entrance of the boss begins
    void Skip();                            // to the end of the jump or of the entrance
    void Resume();                          // back to the fight
    void Watch( const World & _world );     // after each simulated tick

    // once per frame, _seconds of real time after the previous one: moves the camera, returns how fast the simulation must go (1, less in slow motion)
    double Advance( const World & _world, const double _seconds, const bool _playing );

    const SceneRenderer::Shot & Shot() const { return m_shot; }
    bool Over() const { return m_over; }                // the jump or the entrance
    bool Still() const { return m_shot.zoom == 1 && m_shot.offset.DistanceSquared() == 0; } // what is on the screen is where the game sees it
    double Launch() const { return m_launch; }          // [ 0, 1 ] the ship leaving the turntable of the hangar for its flight; 1: gone
    double Progress() const { return m_progress; }      // [ 0, 1 ] of the jump
    double Title() const { return m_title; }            // [ 0, 1 ] how visible the name of the boss is

    static constexpr double jumpZoom{ 2.3 };

private:
    void _Jump( const double _seconds );
    void _Entrance( const World & _world );
    double _Fight( const World & _world, const double _seconds, const bool _playing );

private:
    enum class eAct { fight, jump, entrance };
    eAct m_act{ eAct::fight };
    SceneRenderer::Shot m_shot;
    double m_clock{ 0 };      // seconds since the act began
    bool m_over{ false };
    bool m_fromHangar{ false };
    double m_launch{ 0 }, m_progress{ 0 }, m_title{ 0 };
    double m_startZoom{ 1 };  // of the camera when the act began

    double m_zoom{ 1 };       // of the camera during the fight, and what it looks at, from the ship
    Vector m_offset;
    double m_settling{ -1 };  // seconds since an arrival, < 0: settled
    double m_wreckClock{ 0 }; // seconds since the boss began to come apart
    double m_killClock{ -1 }; // seconds since the last kill of the mission, < 0: none
    Vector m_killPosition;
    bool m_cleared{ false };
};

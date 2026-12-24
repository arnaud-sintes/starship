#pragma once

#include "SpriteBatch.h"


// --------------
class StarField
{
public:
    StarField( const Dimension_ui & _dimension );

public:
    struct Sky
    {
        Vector center;      // of the picture
        double scale{ 1 };  // of the sky on it
        double light{ 1 };  // brighter when the speed stretches it
        Vector hidden;      // a disc without stars: a planet stands there
        double hiddenRadius{ 0 };
    };
    void Draw( SpriteBatch & _sprites, const Vector & _speed, const double _seconds, const Sky & _sky );
    void SetDensity( const double _density ) { m_targetDensity = _density; } // [ 0, 1 ], reached progressively

private:
    struct Layer;
    struct Star;

private:
    const Dimension_ui m_dimension;
    std::random_device m_rndDev;
    std::mt19937 m_rnd;
    const size_t m_maxDimension;
    std::uniform_int_distribution< std::mt19937::result_type > m_rndPos;
    std::vector< Star > m_field;
    double m_density{ 1 };       // share of the field currently drawn
    double m_targetDensity{ 1 };
};


// --------------
struct StarField::Layer
{
    const int density;
    const double speedMin, speedMax;
    const double colorMin, colorMax;
    const double radiusMin, radiusMax;
};


// --------------
struct StarField::Star
{
    double x, y;
    double speed;
    double c;
    double radius;
    double rank; // [ 0, 1 ) fixed: drawn while below the field density
};

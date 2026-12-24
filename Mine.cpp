#include "Mine.h"


void Mine::Update()
{
    grow += 0.1;
    dynamic.radius = 19 + std::sin( grow ) * 2;
}

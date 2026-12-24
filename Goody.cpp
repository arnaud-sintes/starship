#include "Goody.h"


void Goody::Update()
{
    grow += 0.1;
    dynamic.radius = 14 + std::sin( grow ) * 2;
}

// Return brightness in [0,1] at a normalized position in the cell grid.
float customField(vec2 p, float t, float cpu, float ram, float audio) {
    float r = length(p);
    float a = atan(p.y, p.x);
    float spiral = 0.5 + 0.5*cos(50.0*r - 6.0*a + t*1.6);
    return spiral * exp(-4.0*abs(r - 0.28 - 0.1*audio));
}

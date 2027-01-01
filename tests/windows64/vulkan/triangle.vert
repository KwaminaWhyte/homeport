#version 450
// The upper left half of the window, in the colour that the program pushes.
layout(push_constant) uniform Pushed { vec4 colour; } pushed;
layout(location = 0) out vec4 colour;
void main()
{
    gl_Position = vec4(gl_VertexIndex == 1 ? 1.0 : -1.0, gl_VertexIndex == 2 ? 1.0 : -1.0, 0.0, 1.0);
    colour = pushed.colour;
}

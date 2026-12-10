#version 440

layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec3 vertexColor;

layout(location = 0) out vec4 color;

layout(std140, binding = 0) uniform buf {
	mat4 matrix;
	float pointSize;
};

// Note: This is the same shader as simple.vert, but only shaders
// that are used to draw points are allowed to set the point size.
void main()
{
	color = vec4(vertexColor, 1.0);
	gl_Position = matrix * vec4(vertexPosition, 1.0);
	gl_PointSize = pointSize;
}

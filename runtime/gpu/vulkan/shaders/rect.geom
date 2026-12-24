// A rectangle list whose vertex program fetches nothing: the fourth corner can
// only be made from what the program computed for the other three.
#version 450
layout(triangles) in;
layout(triangle_strip, max_vertices = 4) out;
layout(location = 0) in vec4 from[3][16];
layout(location = 0) out vec4 to[16];
// The draw's record (bindings::kRecordLocation), which the pixel stage reads.
layout(location = 16) flat in uint fromRecord[3];
layout(location = 16) flat out uint toRecord;

void corner(int i)
{
    gl_Position = gl_in[i].gl_Position;
    for (int k = 0; k < 16; k++) to[k] = from[i][k];
    toRecord = fromRecord[i];
    EmitVertex();
}

void main()
{
    vec2 p[3];
    for (int i = 0; i < 3; i++)
        p[i] = gl_in[i].gl_Position.w == 0.0 ? gl_in[i].gl_Position.xy : gl_in[i].gl_Position.xy / gl_in[i].gl_Position.w;
    // The right angle is across from the longest side (vertex_window.h RightAngle).
    vec3 across = vec3(dot(p[1] - p[2], p[1] - p[2]), dot(p[2] - p[0], p[2] - p[0]), dot(p[0] - p[1], p[0] - p[1]));
    int r = across.x > across.y && across.x > across.z ? 0 : across.z > across.y && across.z > across.x ? 2 : 1;
    int a = (r + 1) % 3, b = (r + 2) % 3;
    corner(r);
    corner(a);
    corner(b);
    gl_Position = gl_in[a].gl_Position + gl_in[b].gl_Position - gl_in[r].gl_Position;
    for (int k = 0; k < 16; k++) to[k] = from[a][k] + from[b][k] - from[r][k];
    toRecord = fromRecord[r];
    EmitVertex();
}

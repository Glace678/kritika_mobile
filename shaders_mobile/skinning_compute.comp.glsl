#version 310 es
precision highp float;
precision highp int;
layout(local_size_x=64) in;
struct Bone { vec4 r0; vec4 r1; vec4 r2; };
struct InputVertex { vec4 position; uvec4 bone; vec4 weight; };
layout(std430,binding=0) readonly buffer Palette { Bone palette[]; };
layout(std430,binding=1) readonly buffer Inputs { InputVertex vertices[]; };
layout(std430,binding=2) writeonly buffer Outputs { vec4 positions[]; };
void main() {
    uint k=gl_GlobalInvocationID.x;
    if(k>=uint(vertices.length()))return;
    InputVertex v=vertices[k];
    vec3 result=vec3(0.0);
    for(int j=0;j<4;++j) {
        if(v.weight[j]==0.0)continue;
        Bone b=palette[v.bone[j]];
        result+=v.weight[j]*vec3(dot(b.r0,v.position),dot(b.r1,v.position),dot(b.r2,v.position));
    }
    positions[k]=vec4(result,1.0);
}

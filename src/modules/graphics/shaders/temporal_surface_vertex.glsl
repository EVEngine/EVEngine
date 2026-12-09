#ifndef TEMPORAL_LOCATION_BASE
#define TEMPORAL_LOCATION_BASE 5
#endif
struct TemporalSurface { mat4 previousMvp; mat4 staticPreviousMvp; vec4 info; };
layout(std430,set=1,binding=0) readonly buffer TemporalSurfaces { TemporalSurface values[]; } temporalSurfaces;
layout(std430,set=1,binding=1) readonly buffer TemporalBones { mat4 values[]; } temporalBones;
layout(location=TEMPORAL_LOCATION_BASE) out vec4 temporalPreviousClip;
layout(location=TEMPORAL_LOCATION_BASE+1) out vec4 temporalStaticClip;
vec4 temporalPreviousPosition(uint index, vec4 position, uvec4 joints, vec4 weights, uint count) {
    if (count==0u || temporalSurfaces.values[index].info.z<0.5) return position;
    uint offset=uint(temporalSurfaces.values[index].info.w);
    mat4 pose=mat4(0); float total=0;
    for(int i=0;i<4;i++) if(weights[i]>0 && joints[i]<count) {
        pose+=weights[i]*temporalBones.values[offset+joints[i]]; total+=weights[i];
    }
    return total>0 ? (pose/total)*position : position;
}
void writeTemporalSurface(uint index, vec4 currentPosition, vec4 previousPosition) {
    TemporalSurface surface=temporalSurfaces.values[index];
    temporalPreviousClip=vec4(surface.info.xy*2.0,surface.info.z,1.0);
    temporalStaticClip=vec4(0,0,0,1);
    if(surface.info.z>0.5) {
        temporalPreviousClip=surface.previousMvp*previousPosition;
        temporalStaticClip=surface.staticPreviousMvp*currentPosition;
        temporalPreviousClip.z=1.0;
    }
}

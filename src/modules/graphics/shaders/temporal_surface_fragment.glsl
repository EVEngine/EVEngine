#ifndef TEMPORAL_LOCATION_BASE
#define TEMPORAL_LOCATION_BASE 5
#endif
layout(location=TEMPORAL_LOCATION_BASE) in vec4 temporalPreviousClip;
layout(location=TEMPORAL_LOCATION_BASE+1) in vec4 temporalStaticClip;
vec3 temporalSurfaceVelocity() {
    if(temporalPreviousClip.z<0.0 || temporalPreviousClip.w<=1e-6 || temporalStaticClip.w<=1e-6)
        return vec3(0);
    vec2 velocity=(temporalPreviousClip.xy/temporalPreviousClip.w-
                   temporalStaticClip.xy/temporalStaticClip.w)*0.5;
    if(any(greaterThan(abs(velocity),vec2(1)))) return vec3(0);
    return vec3(velocity,1);
}

// Add distant radiance behind atmosphere, fog and the foreground cloud layer.
layout(set=1,binding=7) uniform sampler2D celestialStarMap;

vec2 celestialRotate(vec2 v, float angle) {
    float c = cos(angle), s = sin(angle);
    return vec2(c*v.x-s*v.y, s*v.x+c*v.y);
}

float celestialCrater(vec2 position, vec2 center, float radius) {
    float d = length(position-center)/radius;
    return -.19*(1.0-smoothstep(.55,.97,d))+.13*(smoothstep(.72,.94,d)-smoothstep(.96,1.22,d));
}

float celestialSurface(vec2 projected, float model) {
    if (model > .5) {
        float latitude = projected.y+.028*sin(projected.x*14.0);
        return .8+.16*sin(latitude*31.0)+.04*sin(latitude*68.0);
    }
    float rock = .91+.06*sin(projected.x*13.0+sin(projected.y*12.0))*sin(projected.y*16.0);
    return rock+celestialCrater(projected,vec2(-.31,.22),.24)
               +celestialCrater(projected,vec2(.44,-.17),.17)
               +celestialCrater(projected,vec2(.09,.45),.12);
}

vec3 celestialRadiance(vec3 direction, vec3 light) {
    float rayWidth = length(fwidth(direction));
    vec3 origin = vec3(frame.data[16],frame.data[17],frame.data[18])*.001 +
                  vec3(0,atmosphere.geometry.x,0);
    float height = length(origin);
    origin = (height > 0.0 ? origin/height : vec3(0,1,0)) * max(height,atmosphere.geometry.x+.005);
    vec3 transmission = sunlight(origin,direction);
    if (all(lessThanEqual(transmission,vec3(0)))) return vec3(0);

    vec3 starDirection = direction;
    starDirection.xz = celestialRotate(direction.xz,atmosphere.celestialStyle.x);
    float longitude = dot(starDirection.xz,starDirection.xz) > 1e-12
        ? atan(starDirection.z,starDirection.x) : 0.0;
    vec2 uv = vec2(longitude/(2.0*PI)+.5,
                   acos(clamp(starDirection.y,-1.0,1.0))/PI);
    float night = 1.0-smoothstep(atmosphere.celestialStyle.y,atmosphere.celestialStyle.z,light.y);
    // Cubic cells on the unit sphere avoid a crowded equirectangular pole.
    vec3 cell = starDirection*185.0;
    uvec3 key = uvec3(ivec3(floor(cell)));
    uint hash = (key.x*1597334677u)^(key.y*3812015801u)^(key.z*2798796415u);
    hash = (hash^(hash>>16u))*2246822519u;
    float random = float(hash>>8u)/16777216.0;
    float width = max(.04, 185.0*rayWidth);
    float star = (1.0-smoothstep(.28,.28+width,length(fract(cell)-.5))) /
                 (1.0+width*width);
    vec3 stars = vec3(star*step(random,atmosphere.celestialStars.w)*step(.00001,atmosphere.celestialStars.w));
    if (atmosphere.celestialInfo.y > .5) stars += textureLod(celestialStarMap,uv,0.0).rgb;
    vec3 result = stars*atmosphere.celestialStars.rgb*night;
    float solarEdge = cos(atmosphere.celestialSun.w);
    float solarDot = dot(direction,light);
    float solarAa = max(rayWidth*sin(atmosphere.celestialSun.w),.0000001);
    result += atmosphere.celestialSun.rgb*smoothstep(solarEdge-solarAa,solarEdge+solarAa,solarDot);

    uvec2 phases = uvec2(floatBitsToUint(frame.data[23]),floatBitsToUint(frame.data[27]));
    for (int i=0; i<int(atmosphere.celestialInfo.x); ++i) {
        vec4 orbit = atmosphere.celestialBodies[i].orbit;
        vec4 appearance = atmosphere.celestialBodies[i].appearance;
        vec4 surface = atmosphere.celestialBodies[i].surface;
        uint phaseBits = (phases[i/2]>>uint(14*(i%2)))&0x3fffu;
        float angle = orbit.z+2.0*PI*(float(phaseBits)/16384.0);
        vec3 center = vec3(cos(angle),sin(angle)*cos(orbit.x),sin(angle)*sin(orbit.x));
        center.xz = celestialRotate(center.xz,orbit.y);
        vec3 horizontal = vec3(-sin(angle),cos(angle)*cos(orbit.x),cos(angle)*sin(orbit.x));
        horizontal.xz = celestialRotate(horizontal.xz,orbit.y);
        vec3 vertical = cross(center,horizontal);
        // A ray against a unit sphere placed at the distance implied by its angular radius.
        float centerDistance = 1.0/sin(appearance.w);
        float facing = dot(direction,center);
        vec2 projected = centerDistance*vec2(dot(direction,horizontal),dot(direction,vertical));
        float radial = length(projected);
        float aa = clamp(rayWidth*centerDistance,.001,.25);
        if (facing <= 0.0) continue;
        float disk = 1.0-smoothstep(1.0-aa,1.0+aa,radial);
        float sphereDistance = centerDistance*facing-sqrt(max(0.0,1.0-radial*radial));
        vec3 normal = direction*sphereDistance-center*centerDistance;
        float phase = mix(surface.x,1.0,max(0.0,dot(normal,light)));
        float surfacePattern = celestialSurface(projected,surface.w);
        vec3 body = appearance.rgb*phase*surfacePattern;
        if (surface.y > 1.0) {
            vec3 ringNormal = cos(surface.z)*center+sin(surface.z)*vertical;
            float incidence = dot(direction,ringNormal);
            if (incidence > .001) {
                float ringDistance = centerDistance*cos(surface.z)/incidence;
                float r = length(direction*ringDistance-center*centerDistance);
                float ring = smoothstep(1.13,1.19,r)*(1.0-smoothstep(surface.y-.07,surface.y,r));
                vec3 ringColor = appearance.rgb*(.35+.2*sin(r*43.0));
                if (ringDistance > sphereDistance) {
                    result = mix(result,ringColor,ring*.75);
                    result = mix(result,body,disk);
                } else {
                    result = mix(result,body,disk);
                    result = mix(result,ringColor,ring*.75);
                }
                continue;
            }
        }
        result = mix(result,body,disk);
    }
    return result*transmission;
}

#pragma once

// Native OpenGL and WebGL 2 share the same scene and HUD shaders.
namespace shaders {
#ifdef __EMSCRIPTEN__
constexpr const char* preamble = "#version 300 es\n"
                                 "precision highp float;\n"
                                 "precision highp int;\n"
                                 "precision highp sampler2DShadow;\n";
#else
constexpr const char* preamble = "#version 330\n";
#endif

constexpr const char* scene = R"GLSL(
layout(location=0) in vec3 vertex;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 center;
layout(location=3) in mat3 axes;
layout(location=6) in vec4 paint;
layout(location=7) in vec3 tint;
uniform bool depthOnly;
uniform vec3 roomSize;
uniform vec3 eye;
uniform mat3 view;
uniform vec2 focal;
out vec3 world, N, shadow, local, albedoTint;
flat out float material;
flat out mat3 basis;
flat out vec3 extent;
void main() {
    world = center + axes*vertex;
    extent = vec3(length(axes[0]), length(axes[1]), length(axes[2]));
    basis = mat3(axes[0]/extent.x, axes[1]/extent.y, axes[2]/extent.z);
    local = vertex*extent;
    N = basis * (normal/extent);
    albedoTint = paint.rgb * tint;
    material = paint.a;
    vec2 sunOffset = vec2(-.61,.22);
    vec2 shadowSpan = (roomSize.xy + abs(sunOffset)*roomSize.z)*.5;
    vec2 mid = (roomSize.xy + sunOffset*roomSize.z)*.5;
    shadow = vec3((world.xy+sunOffset*world.z-mid)/(shadowSpan+100.), 1.-2.*(world.z+20.)/(roomSize.z+80.));
    if (depthOnly) {
        gl_Position = paint.a<0. ? vec4(2,2,2,1) : vec4(shadow,1.);
    } else {
        vec3 v = (world-eye)*view;
        // The Unreal camera looks along local +X, +Y goes right, +Z goes up.
        gl_Position = vec4(v.yz*focal, v.x*1.0005-1.00025, v.x);
    }
}
)GLSL";

constexpr const char* depth = "void main() {}";

constexpr const char* lighting = R"GLSL(
in vec3 world, N, shadow, local, albedoTint;
flat in float material;
flat in mat3 basis;
flat in vec3 extent;
uniform vec3 eye;
uniform int shape;
uniform sampler2DShadow sunMap;
uniform vec3 roomSize, mainLight, wingLight, closetLight, windowLight;
uniform vec3 lampLights[8];
uniform int lampCount;
uniform vec2 corner;
uniform vec4 preview;
out vec4 color;
float visibility(vec3 n, vec3 sun) {
    vec3 coord = shadow*.5+.5;
    // Account for the depth slope across a 3x3 kernel on walls and vertical edges.
    float slope = length(n.xy) / max(.15,dot(n,sun));
    coord.z -= (.16+1.05*slope)/(roomSize.z+80.);
    float value=0.;
    for (int y=-1;y<=1;++y)
        for (int x=-1;x<=1;++x)
            value+=texture(sunMap,coord+vec3(vec2(x,y)*.00052,0));
    return value/9.;
}
float hash(vec2 p) {
    vec3 a = fract(p.xyx*.1031);
    a += dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float noise(vec2 p) {
    vec2 ij=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(ij),hash(ij+vec2(1,0)),f.x),
               mix(hash(ij+vec2(0,1)),hash(ij+1.),f.x),f.y);
}
float pointLight(vec3 delta, vec3 n, float radius) {
    return max(0.,dot(n,normalize(delta)))/(1.+dot(delta,delta)/(radius*radius));
}
vec4 jadePane(vec3 V, vec3 n) {
    // Coordinates and light sources are in the lamp's frame.
    vec3 bulb = vec3(abs(local.x)-11.7,local.y,local.z-34.15);
    float warmth=1./(1.+dot(bulb,bulb)/135.);
    float u=abs(albedoTint.x/albedoTint.z-.5), v=albedoTint.y;
    vec2 p=local.xy*.68+local.z*.31;
    float grain=noise(p)*.75+noise(p*2.6)*.25;
    vec3 glass=mix(vec3(.31,.51,.18),vec3(.09,.23,.12),v);
    glass+=vec3(.74,.63,.23)*warmth+vec3(.31,.35,.14)*(grain-.5);
    // Opaque bronze ribs, rim, leaves and three pointed arches per pane.
    float arch=abs(u-.20*(1.-pow(v/.285,2.)));
    arch=min(arch,abs(abs(u-.34)-.135*(1.-pow(v/.18,2.))));
    float edge=min(.5-u,v*.55);
    float leaf=abs(u-.19*sin(4.5*(v-.285)));
    float feather=clamp(fwidth(u)+fwidth(v),.002,.05);
    float metal=1.-smoothstep(.0,feather,min(min(edge-.018,arch-.006),leaf-.003));
    float grazing=pow(1.-min(1.,abs(dot(n,V))),3.);
    vec4 pane=vec4(glass+grazing*.12,.77+grazing*.11+grain*.10);
    return mix(pane,vec4(.29,.18,.09,1.),metal);
}
void main() {
    vec3 sun=normalize(vec3(.61,-.22,1.));
    vec3 V=normalize(eye-world), n=normalize(N);
    if (shape==4) {
        color=jadePane(V,n);
        return;
    }
    if (shape==0) {
        float bevel = min(.65,min(extent.x,min(extent.y,extent.z))*.24);
        vec3 edge = max(abs(local)-extent+bevel,0.);
        n=normalize(basis*(sign(local)*edge));
    }
    vec3 albedo=albedoTint;
    bool floorBoard=material==3.;
    if (floorBoard || material==1.) {
        vec2 uv=extent.x>extent.y ? world.xy : world.yx;
        uv.y+=noise(uv*vec2(.025,.12))*.8;
        float rough = noise(uv*vec2(.18,3.));
        float grain = noise(uv*vec2(.045,.56))-.5;
        albedo*=.96+rough*.08+grain*.14;
    }
    float light=material<0. ? 1. : visibility(n,sun);
    float facing=max(dot(n,sun),0.);
    // Late afternoon shaft through the window. Penumbra widens away from the sill.
    float distanceToWindow = roomSize.x - world.x;
    vec2 glass = world.yz + vec2(-.22,1.)*(distanceToWindow-4.)/.61-windowLight.yz;
    vec2 outside=abs(glass)-vec2(79,57);
    float spill = (1.-smoothstep(-8.,20.,max(outside.x,outside.y)))*smoothstep(2.,16.,distanceToWindow);
    vec2 walls = min(abs(world.xy),abs(roomSize.xy-world.xy));
    if (world.x < corner.x) walls.y = min(walls.y,abs(corner.y-world.y));
    if (world.y > corner.y) walls.x = min(walls.x,abs(corner.x-world.x));
    float occlusion=.66+.34*smoothstep(0.,58.,min(walls.x,walls.y)+min(abs(roomSize.z-world.z),abs(world.z)));
    occlusion *= .79+.21*smoothstep(0.,32.,walls.x+walls.y);
    float lamp=pointLight(mainLight-world,n,240.);
    float wing=pointLight(wingLight-world,n,158.);
    float jade=0.;
    for (int i=0; i<lampCount; ++i) jade+=pointLight(lampLights[i]-world,n,55.);
    float closet=pointLight(closetLight-world,n,90.);
    float window=pointLight(windowLight-world,n,158.);
    vec3 warmth=vec3(1.,.90,.76);
    vec3 lit=vec3(.41,.405,.405)+n.z*.055;
    lit += warmth*(lamp*.57+wing*.34+closet*.75+jade*.68);
    lit += vec3(.83,.92,1.)*window*.61;
    lit += warmth*facing*light*(.43+spill*1.1);
    if (world.x < corner.x) lit -= vec3(.07)*smoothstep(1.,25.,world.y-corner.y);
    vec3 H=normalize(sun+V);
    float shine=pow(max(dot(n,H),0.),floorBoard ? 22. : 56.)*facing*light;
    vec3 result=pow(max(albedo*albedo*lit*occlusion+shine*(floorBoard ? .08 : .16),vec3(0)),vec3(.5));
    if (material==-2.) result=albedo*1.14;
    if (preview.a>0.) result=mix(result,preview.rgb,.60);
    color=vec4(result,preview.a>0. ? preview.a : 1.);
}
)GLSL";

constexpr const char* hud = R"GLSL(
uniform vec4 rect;
uniform vec2 scale;
out vec2 uv;
void main() {
    uv=vec2(gl_VertexID%2,gl_VertexID/2);
    gl_Position=vec4((rect.xy+uv*rect.zw)*scale+vec2(-1.,1.),0.,1.);
}
)GLSL";
constexpr const char* ink = R"GLSL(
uniform sampler2D label;
uniform bool isLabel, isIcon;
uniform vec4 tint, rect;
uniform float radius;
in vec2 uv;
out vec4 color;
void main() {
    color=tint;
    if (isIcon) {
        color = texture(label,uv) * vec4(1.,1.,1.,tint.a);
    } else if (isLabel) {
        color.a *= texture(label,uv).a;
    } else if (radius > 0.) {
        float r = min(radius, min(rect.z,rect.w)*.5);
        vec2 edge = (abs(uv-.5)-.5)*rect.zw + r;
        color.a *= clamp(r+.5-length(max(edge,0.)),0.,1.);
    }
}
)GLSL";
} // namespace shaders

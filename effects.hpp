#pragma once
// Evaluate light on the character grid; composite glyphs at output resolution.
constexpr char fieldShader[] = R"(
uniform vec2 size, mouse;
uniform float time, cpu, ram, audio;
uniform int mode;
uniform sampler2D movie;
uniform vec2 crop;
out uint level;

float hash(float n) {return fract(sin(n * 195.12) * 4375.24);}
float field(vec2 p) {
    vec2 uv = p/size;
    vec2 q = (p-size*.5)/min(size.x,size.y);
    float t=time*.55;
    float d=length(p-mouse);
    float ripple=exp(-d/115.)*(.6+.4*cos(.13*d-6.*time));
    float light;
    if(mode==1){
        float x=floor(p.x/10.);
        float stepY=floor(p.y/18.);
        float seed=hash(x+42.);
        float speed=4.+14.*seed;
        float age=mod(stepY+time*speed+hash(x)*119.,37.+40.*seed);
        light=exp(-age*.082)*(.38+.65*hash(x*123.+stepY+floor(time*3.)));
        if(age<1.) light=1.;
    } else if(mode==2) {
        float a=atan(q.y,q.x);
        float r=length(q);
        float arc=r-.27-.055*sin(a*3.+t)-.025*cos(a*7.-3.*t)-audio*.06;
        float bands=.5+.5*cos(120.*arc+t*5.);
        light=exp(-abs(arc)*14.)*(.42+.6*bands);
        light+=.42*exp(-abs(arc-.13)*100.);
        light+=.3*exp(-r*10.);
    } else if(mode==3) {
        float x=q.x;
        float sun=length(q-vec2(.13,.105));
        light=sun<.185 ? (.53+.38*smoothstep(-.07,.15,q.y))*step(.15,fract(p.y/54.)) :
              .22*exp(-abs(sun-.185)*9.);
        light+=step(.992,hash(floor(p.x/10.)+900.*floor(p.y/18.)))*(.4+.26*sin(t*4.+p.x));
        for(int i=0;i<4;i++){
            float z=float(i);
            float h=-.035-z*.081+.057*sin(x*6.+t*(.1+z*.09)+z*3.)
                    +.021*cos(x*27.+t*.4+z*2.)+.013*cos(x*55.+z+t);
            if(q.y<h) light=.09+(.43-.07*z)*exp((q.y-h)*12.);
        }
    } else if(mode==6) {
        vec3 pixel=texture(movie,(uv-.5)*vec2(crop.x,-crop.y)+.5).rgb;
        return dot(pixel,vec3(.2126,.7152,.0722));
    } else if(mode==4 || mode==7){
        return 0.;
    } else if(mode==8) {
        light=customField(q,time,cpu,ram,audio);
    } else {
        float wave=.23*sin(4.*q.x+t)+.12*cos(7.*q.x-t);
        float h=q.y-wave-.024*sin(q.x*19.+t*4.)*(.5+ram+audio);
        float bands=sin(45.*h+4.*sin(6.*q.x+t)-3.*t);
        light=exp(-8.*abs(h))*(.73+.27*bands);
    }
    return (light+ripple)*(1.+cpu*.8+audio*.6);
}
void main() {
    float v=clamp(field(gl_FragCoord.xy*vec2(10.,18.)),0.,1.);
    level=uint(roundEven(v*255.));
}
)";

constexpr char compositeShader[] = R"(
uniform sampler2D atlas, movie;
uniform usampler2D grid, drawing;
uniform int mode, palette;
uniform bool overlay;
uniform vec2 size,crop;
out vec4 color;
const int ramp[12]=int[](0,14,26,13,29,11,10,79,88,5,3,32);
const vec3 dim[4]=vec3[](vec3(.08,.75,.9),vec3(.52,.3,.92),vec3(.04,.67,.40),vec3(.93,.31,.16));
const vec3 bright[4]=vec3[](vec3(1.,.68,.30),vec3(1.,.64,.86),vec3(.70,1.,.68),vec3(1.,.88,.58));
const vec3 bg[4]=vec3[](vec3(.014,.035,.07),vec3(.04,.022,.09),vec3(.008,.045,.04),vec3(.07,.025,.028));
void main(){
    ivec2 tile=ivec2(10,18);
    ivec2 xy=ivec2(gl_FragCoord.xy);
    ivec2 cell=xy/tile;
    float v=float(texelFetch(grid,cell,0).r)/255.;
    int glyph=ramp[int(v*11.+.5)];
    if(mode==1 && v>.085) glyph=1+(cell.x*17+cell.y*7+int(v*31.))%94;
    vec3 base=bg[palette];
    if(mode==5) {
        base=texture(movie,(gl_FragCoord.xy/size-.5)*vec2(crop.x,-crop.y)+.5).rgb;
        glyph=0;
    }
    if(overlay || mode==4 || mode==7){
        ivec2 at=cell-(ivec2(size)/tile-ivec2(80,24))/2;
        if(all(greaterThanEqual(at,ivec2(0))) && at.x<80 && at.y<24) {
            int g=int(texelFetch(drawing,ivec2(at.x,23-at.y),0).r);
            if(g>0){glyph=g;v=.96;base=bg[palette];}
        }
    }
    float ink=texelFetch(atlas,xy%tile+ivec2(glyph*10,0),0).r;
    vec3 tint=mix(dim[palette],bright[palette],smoothstep(.36,.94,v));
    color=vec4(base+ink*tint*(.46+v),1.);
}
)";

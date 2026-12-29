#pragma once

// The procedural scenes share an ASCII atlas and a small clock texture.
// Distances use the shorter screen side so circles stay round in portrait.
constexpr char themesShader[] = R"(
uniform vec2 size, mouse;
uniform float time, cpu, audio, asciiMix;
uniform int mode, widgets;
uniform bool overlay;
uniform sampler2D atlas, clockFace;
uniform usampler2D drawing;
out vec4 color;

float hash2(vec2 p) {
    vec3 v=fract(p.xyx*vec3(.1031,.1030,.0973));
    v+=dot(v,v.yzx+33.33);
    return fract((v.x+v.y)*v.z);
}
float noise1(float x) {
    float f=fract(x);
    return mix(hash2(vec2(floor(x),1)),hash2(vec2(floor(x)+1.,1)),f*f*(3.-2.*f));
}
float ridge(float x) {
    return .57*noise1(x)+.25*noise1(x*3.1)+.12*noise1(x*9.5)+.06*noise1(x*23.);
}
float stars(vec2 p, float t) {
    vec2 g=p*64.;
    vec2 id=floor(g);
    float h=hash2(id);
    if(h<.80) return 0.;
    vec2 d=abs(fract(g)-(.16+.68*vec2(hash2(id-19.),hash2(id+6.))));
    float r=length(d);
    float a=pow(h,13.)*(.69+.29*sin(t*1.5+100.*h));
    float l=1.-smoothstep(.007,.062+.049*a,r);
    if(h>.994) l+=.65*exp(-20.*min(d.x,d.y)-6.*r);
    return l*a;
}
float glyphAt(vec2 xy,vec2 tile,int index) {
    ivec2 offset=ivec2(fract(xy/tile)*vec2(10,18));
    return texelFetch(atlas,offset+ivec2(10*index,0),0).r;
}
float ascii(vec2 xy,vec2 tile,float level) {
    const int ramp[14]=int[](0,14,26,13,29,11,10,79,88,37,5,3,32,55);
    return glyphAt(xy,tile,ramp[int(clamp(level*13.+.5,0.,13.))]);
}
float pineLine(float x,float y,float seed) {
    float id=floor(x);
    float h=.42+.58*hash2(vec2(id,seed));
    float v=y/h;
    float s=abs(fract(x)-.5);
    float w=(1.-v)*(.32+.20*fract(v*6.));
    return (v<0. || (v<1. && (s<w || s<.022)))?1.:0.;
}
vec3 fjord(vec2 p,vec2 uv,float k,float pulse,float t) {
    float water=.295;
    float below=max(0.,water-uv.y);
    float x=p.x;
    float y=uv.y;
    float band=floor(gl_FragCoord.y/2.);
    float drift=hash2(vec2(band,3.))-.5;
    float shift=below*(.065*sin(t*1.6+band*2.7)+.09*drift+.04*sin(x*40.+t));
    if(below>0.){ y=water+below*.86+shift*.5; x+=shift; }
    vec2 sky=vec2(x,(y-.5)*size.y/k);
    float h=clamp((y-water)*1.4,0.,1.);
    vec3 col=mix(vec3(.79,.70,.66),vec3(.28,.52,.62),smoothstep(.0,.47,h));
    col=mix(col,vec3(.035,.076,.17),smoothstep(.21,1.,h));
    float ribbon=.716+.078*sin(5.*x+t*.17)+.049*sin(x*10.+t*.32);
    float aurora=exp(-abs(y-ribbon)*(y>ribbon?6.:28.));
    aurora*=.12+.33*ridge(4.*x+t*.1)+.22*noise1(90.*x+t*.48);
    col+=vec3(.015,.65,.36)*aurora*smoothstep(.35,.8,y);
    col+=vec3(.36,.03,.43)*exp(-abs(y-ribbon-.078)*13.)*(.25+.4*noise1(x*45.-t*.21));
    col+=vec3(.7,.92,1.)*stars(sky,t)*smoothstep(.42,.85,y);
    float mx=size.x>size.y?.29:.16;
    float moon=length(vec2(x-mx,(y-.61)*size.y/k));
    col+=vec3(.34,.28,.18)*exp(-11.*moon);
    col=mix(col,vec3(1.,.959,.816),1.-smoothstep(.071,.073,moon));
    // Four offset ridges leave a narrow, bright channel between the banks.
    float valley=smoothstep(.0,.83,abs(x-.055));
    float a=.348+.142*valley+.212*ridge(4.6*x+11.);
    float summit=abs(x+.19);
    float volcano=.611-.55*summit+.009*noise1(x*45.);
    float slope=max(0.,1.-summit*3.);
    a=max(a,volcano);
    float b=.299+.145*valley+.16*ridge(5.2*x+97.);
    if(y<a) {
        float snow=smoothstep(.485,.58,a)*smoothstep(.0,.058,y-a+.053+.023*noise1(x*75.));
        col=mix(vec3(.27,.40,.54),vec3(.64,.77,.83),snow);
        col+=.09*(1.-smoothstep(.30,a,y));
        if(a==volcano){
            float veins=noise1((x+.19)/(.644-y)*22.);
            col=mix(vec3(.185,.31,.445),vec3(.315,.43,.535),veins+.3*sign(x+.19));
            float cap=smoothstep(.538,.55,y+.047*veins+.018*noise1(x*70.));
            col=mix(col,vec3(.83,.88,.90)*(.84+.16*sign(x+.19)),cap);
            col+=.1*(1.-slope);
        }
    }
    float mist=.34*exp(-abs(y-.452-.023*noise1(x*4.+t*.043))*48.)*ridge(x*7.+t*.064);
    col=mix(col,vec3(.82,.88,.93),mist);
    if(y<b) col=mix(vec3(.28,.44,.54),vec3(.13,.25,.365),smoothstep(.29,b,y));
    float c=.278+.129*valley+.042*ridge(x*9.+122.);
    if(pineLine(x*130.,(y-c)*36.,3.)>0.) col=vec3(.068,.165,.247)+.05*(1.-valley);
    float shore=.245+.055*ridge(x*6.+8.)+.16*valley;
    if(pineLine(x*51.,(y-shore)*13.,35.)>0.) col=vec3(.025,.079,.132);
    if(below>0.) {
        col=mix(col*vec3(.49,.65,.76),vec3(.012,.053,.12),smoothstep(.0,.35,below));
        float shimmer=exp(-abs(x-mx+shift*2.)*17.)*(.56+.44*sin(1.5*band+t*1.45));
        col+=vec3(.81,.8,.58)*shimmer*(1.-smoothstep(.0,.31,below));
        col+=.058*vec3(.52,.9,1.)*noise1(band)*sin(23.*x+band+t);
    }
    // Framing spruces in the foreground.
    float edge=2.*abs(p.x)/(size.x/k);
    if(edge>.56 && uv.y<.46) {
        float bank=.017+.235*smoothstep(.56,1.,edge);
        if(pineLine(p.x*19.,(uv.y-bank)*4.9,21.)>0.) col=vec3(.012,.036,.075);
    }
    col+=vec3(.22,.58,.63)*pulse;
    return col;
}
// Arched, feathered fronds. Each tree is evaluated only near its crown.
float palm(vec2 q,float sway) {
    if(q.y<0. || q.y>1.31 || abs(q.x)>.55) return 0.;
    float stem=.085*q.y*q.y;
    if(abs(q.x-stem)<.021-.012*q.y && q.y<1.01) return 1.;
    if(q.y<.59) return 0.;
    q-=vec2(.085,1.);
    float side=sign(q.x);
    q.x=abs(q.x);
    for(int i=0;i<5;++i){
        float f=float(i);
        float len=.24+.17*sin(.8*f+.11)+.026*side;
        float u=q.x/len;
        if(u>1.)continue;
        float bend=(.19+.022*f)*4.*u*(1.-u);
        float h=bend+(-.37+.133*f)*u+.028*sin(sway+f*2.)*u;
        float vein=q.y-h;
        float tips=.028+.08*fract(u*13.+vein*1.35);
        if(vein<.019*(1.-u) && vein>-(.011+tips*sin(u*3.14))) return 1.;
    }
    return 0.;
}
vec3 outrun(vec2 p,vec2 uv,float k,float pulse,float t) {
    float h=(uv.y-.347)*size.y/k;
    float x=p.x;
    vec3 col=mix(vec3(.93,.18,.39),vec3(.31,.057,.415),smoothstep(-.05,.23,h));
    col=mix(col,vec3(.035,.019,.115),smoothstep(.09,.58,h));
    col+=stars(p,t)*vec3(.7,.74,1.)*smoothstep(.08,.38,h);
    vec2 s=vec2(x,h-.16);
    float radius=.215+.007*audio;
    float r=length(s);
    col+=vec3(.48,.116,.085)*exp(-8.*max(0.,r-radius));
    float slice=(s.y+radius)/(.028);
    float cut=.93*(1.-smoothstep(-.05,.24,h));
    float sun=(1.-smoothstep(radius-.001,radius+.001,r))*smoothstep(cut,cut+.048,fract(slice)+step(.239,h));
    vec3 sunset=mix(vec3(1.,.20,.69),vec3(1.,.48,.24),smoothstep(.04,.285,h));
    sunset=mix(sunset,vec3(1.,.94,.48),smoothstep(.245,.39,h));
    col=mix(col,vec3(.36,.036,.34),.75*(1.-sun)*(1.-smoothstep(radius-.004,radius+.002,r)));
    col=mix(col,sunset,sun);
    for(int i=0;i<3;i++) {
        float z=float(i);
        float side=smoothstep(.035,.69,abs(x+.02));
        float peak=(.046+.23*side)*(.25+.96*ridge(x*6.+z*23.+6.))*(1.-.24*z);
        if(h<peak) {
            vec3 tint=mix(vec3(.331,.064,.39),vec3(.058,.024,.166),z*.49);
            float facets=.07*noise1(x*75.+h*34.+z*7.);
            col=tint+vec3(.89,.22,.93)*(facets+exp(-abs(peak-h)*370.)*.55);
        }
    }
    if(h<0.){
        float depth=-h;
        float z=1./(depth+.052);
        vec2 lines=vec2(x*.94*z,z*.59+t*.53);
        vec2 w=max(fwidth(lines),vec2(.0001));
        vec2 dist=abs(fract(lines+.5)-.5)/w;
        float l=min(dist.x,dist.y);
        float strength=(1.-smoothstep(.15,1.35,l))+.32*exp(-l*.42);
        vec3 neon=mix(vec3(1.,.117,.64),vec3(.08,.67,1.),smoothstep(.05,.37,depth));
        col=vec3(.048,.014,.132)+vec3(.41,.037,.24)*exp(-16.*depth);
        col+=neon*strength*smoothstep(.0,.055,depth);
        col+=vec3(.20,.01,.095)*exp(-abs(x)*7.-depth*4.);
    }
    col+=vec3(.86,.22,.52)*exp(-abs(h)*130.)+pulse*vec3(.6,.12,.58);
    if(h>0.){
        float span=.5*size.x/k;
        float hand=sign(x);
        vec2 tree=vec2(abs(x)-span*.73,h);
        float ht=(hand>0.?.308:.358)*min(1.,span*1.59);
        float a=palm(tree/ht,t*.87+hand);
        float b=palm(vec2(-tree.x-.11*span,h)/(.62*ht),t*.72);
        col=mix(col,vec3(.035,.013,.082),max(a,b));
    }
    return col;
}
float accretion(vec2 p,float t) {
    // Fold the rear of the disc up around the shadow. The front rim crosses it.
    float x=p.x, y=p.y;
    float r=length(p);
    float a=atan(y,x);
    float horizon=.172;
    float arc=length(vec2(x*.87,y*1.08));
    float top=exp(-abs(arc-.229)*35.)*smoothstep(-.01,.12,y);
    float bottom=exp(-abs(arc-.187)*66.)*smoothstep(-.01,.12,-y);
    float distance=abs(y+.049*exp(-x*x*10.));
    float width=.021+.032*abs(x);
    float disk=exp(-distance/width)*exp(-abs(x)*1.52);
    float fade=1.-smoothstep(.29,.83,abs(x));
    float orbit=sin(arc*330.+3.*a+2.*sin(4.*a-t)+t*2.);
    float gas=.56+.28*sin(390.*distance+5.*sin(12.*x+t)-2.*t)+.16*sin(distance*920.+x*42.-t);
    float swirl=.5+.5*sin(a*3.+t*1.2+20.*r+2.*sin(t+a*5.));
    float v=max(top*(.73+.26*orbit),bottom*(.65+.25*orbit));
    v+=.21*exp(-abs(r-.255)*15.)*swirl;
    v+=.8*exp(-abs(r-horizon)*150.);
    v*=smoothstep(horizon-.004,horizon+.002,r);
    v+=disk*fade*(.88+.72*gas);
    v+=.68*exp(-distance*210.)*fade;
    return max(0.,v*(1.-x*.62));
}
vec3 singularity(vec2 p,float k,float pulse,float t,vec2 tile) {
    float scale=size.y>size.x?.72:1.;
    vec2 xy=gl_FragCoord.xy;
    vec2 center=(floor(xy/tile)+.5)*tile;
    float tilt=.145+.035*sin(t*.17);
    mat2 rot=mat2(cos(tilt),sin(tilt),-sin(tilt),cos(tilt));
    vec2 a=rot*(p/scale);
    vec2 q=rot*((center-size*.5)/k/scale);
    float v=accretion(q,t)+pulse*.62;
    float r=length(a);
    float glow=accretion(a,t);
    float ink=ascii(xy,tile,pow(clamp(v,0.,1.),.79));
    float starscape=stars(p*(1.+.014/(.02+r*r)),t)*smoothstep(.18,.22,r);
    vec3 col=vec3(.008,.015,.029)+vec3(.54,.65,.85)*starscape;
    vec3 amber=vec3(1.,.42,.105);
    vec3 heat=mix(amber,vec3(1.,.93,.74),smoothstep(.38,1.25,v));
    col+=amber*(.15*glow+.052*exp(-abs(r-.22)*10.));
    col+=heat*mix(glow,ink*(.38+v*1.32),asciiMix);
    col+=vec3(.92,.56,.27)*exp(-abs(r-.171)*490.)*.6;
    return col;
}
uniform sampler2D petTex;
uniform vec4 petCenter;
uniform vec3 firefly;
float lineSegment(vec2 p,vec2 a,vec2 b){
    vec2 d=b-a;
    return length(p-a-d*clamp(dot(p-a,d)/dot(d,d),0.,1.));
}
float smoothNoise(vec2 p) {
    vec2 a=floor(p),u=fract(p);
    u=u*u*(3.-2.*u);
    return mix(mix(hash2(a),hash2(a+vec2(1,0)),u.x),mix(hash2(a+vec2(0,1)),hash2(a+1.),u.x),u.y);
}
vec3 metropolis(vec2 p,vec2 uv,float t,float k){
    float h=(uv.y-.236)*size.y/k;
    float x=p.x;
    float wave=hash2(vec2(floor(gl_FragCoord.y*.5),0));
    if(h<0.) x+=.028*sin(82.*h+t*2.+wave*9.);
    float y=abs(h);
    float haze=exp(-abs(x-.08)*2.5-y*3.);
    vec3 col=mix(vec3(.026,.028,.118),vec3(.445,.123,.515),exp(-3.9*y));
    col+=vec3(.49,.11,.24)*haze;
    col+=.072*smoothNoise(vec2(x*4.+t*.08,y*13.));
    col+=vec3(.44,.55,.98)*stars(vec2(x,y),t)*.64;
    float moon=length(vec2(x+.214,y-.401));
    col+=vec3(.38,.17,.54)*exp(-9.*moon);
    col=mix(col,vec3(.91,.70,.97),1.-smoothstep(.078,.08,moon));
    for(int j=0;j<4;j++){
        float f=float(j);
        float w=.044+.027*f;
        float id=floor((x+1.414*f)/w);
        float a=hash2(vec2(id,f+35.));
        float b=hash2(vec2(id,f+41.));
        float top=(.115+.28*a+.21*smoothstep(.15,.55,abs(x)))*(1.-f*.18);
        float local=fract((x+1.414*f)/w);
        float dx=abs(local-.5);
        vec3 neon=b<.32?vec3(.14,.79,1.):(b<.76?vec3(1.,.09,.59):vec3(1.,.6,.38));
        float beacon=length(vec2(dx*w,y-top-.053));
        if(a>.6 && dx*w<.0014 && y<top+.053)col=vec3(.055,.058,.157);
        if(a>.6)col+=neon*exp(-beacon*347.)*(.65+.35*sin(t*4.+id));
        if(y<top && dx<.464){
            col=mix(vec3(.114,.1,.285),vec3(.017,.027,.093),f*.31);
            col+=vec3(.08,.02,.08)*step(.69,local);
            vec2 panes=vec2(local*9.,y*93./(1.+f*.19));
            float on=hash2(floor(panes)+vec2(id*41.,f*33.));
            if(on>.56 && fract(panes.x)<.49 && fract(panes.y)<.43 && dx<.405) col+=neon*(.23+.46*on);
            if(a>.53 && dx<.42 && local<.25 && y>top*.25 && y<top*.91){
                float stripe=step(.24,fract(y*99.));
                col+=neon*(.25+.75*stripe)*(.8+.2*sin(t*3.+id));
            }
            col+=neon*.45*exp(-abs(dx-.45)*92.);
            if(y>top-.002)col+=.49*neon;
        }
    }
    if(h<0.){
        col=col*(.24+.52*wave)+vec3(.026,.055,.12);
        col+=vec3(.15,.32,.52)*exp(-abs(x-.17+wave*.13)*8.)*(.4+.6*sin(380.*h+t));
    }
    col+=vec3(.09,.48,.96)*exp(-abs(h)*240.);
    // Parallax raindrops and a moving elevated light trail.
    for(int j=0;j<2;j++){
        float f=float(j);
        vec2 g=vec2(p.x*129.-p.y*18.,p.y*8.+t*(7.+4.*f))*(1.+f*.62);
        float rain=hash2(floor(g));
        if(rain>.71) col+=vec3(.48,.69,.97)*(.16+.12*f)*exp(-abs(fract(g.x)-.5)*15.-fract(g.y)*7.);
    }
    float track=.074+.03*x;
    if(abs(h-track)<.008)col*=.13;
    col+=vec3(.25,.91,1.)*exp(-abs(h-track-.003)*510.)*smoothstep(.1,.96,fract((x-t*.28)*.58));
    return col;
}
vec3 blossom(vec2 p,vec2 uv,float t,float k){
    float h=(uv.y-.32)*size.y/k;
    float x=p.x;
    float y=abs(h);
    float jitter=hash2(vec2(floor(gl_FragCoord.y*.52),2.));
    if(h<0.)x+=y*.138*sin(y*190.+t*2.+jitter*13.);
    vec3 col=mix(vec3(1.,.65,.53),vec3(.232,.105,.27),smoothstep(.01,.65,y));
    col+=.068*ridge(x*1.6+y*23.+t*.057);
    float d=length(vec2(x-.052,y-.196));
    col=mix(col,vec3(1.,.91,.714),1.-smoothstep(.158,.16,d));
    for(int j=0;j<4;j++){
        float f=float(j);
        float m=(.15-.032*f+.184*smoothstep(.12,.82,abs(x)))*(.32+ridge(x*4.+f*12.));
        if(y<m)col=mix(vec3(.69,.33,.41),vec3(.126,.064,.175),f/3.)+.065*(1.-y/m);
    }
    // A gate silhouetted on a spit of land.
    vec2 q=vec2(abs(x-.052),y);
    float roof=.304+.036*pow(q.x/.236,2.);
    if((abs(q.x-.128+.014*q.y)<.013 && q.y<.313) ||
       (q.x<.235 && abs(q.y-roof)<.015) ||
       (q.x<.196 && abs(q.y-.239)<.009) ||
       (q.x<.016 && q.y>.23 && q.y<.3) ||
       (q.x<.17 && abs(q.y-.281)<.007))col=vec3(.32,.048,.077);
    if((q.x<.247 && abs(q.y-roof-.015)<.008) || (q.y<.037 && abs(q.x-.128)<.02))col=vec3(.085,.041,.117);
    if(y<.016+.022*ridge(36.*x))col=vec3(.093,.042,.098);
    if(h<0.){
        col=mix(col,vec3(.136,.072,.228),.35+min(.52,y));
        col+=vec3(.8,.415,.213)*exp(-abs(x-.055)*11.)*(.65+.35*cos(480.*y+t+jitter*10.));
    }
    // Cherry bough with little tiers of blossom.
    vec2 a=vec2(uv.x,uv.y);
    float limb=.725+.12*sin(6.6*a.x+.65);
    if(a.x<.435 && abs(a.y-limb)<.081*(.45-a.x)) col=vec3(.11,.047,.116);
    if(a.x<.32 && abs(a.y-.671-.45*a.x)<.061*(.32-a.x))col=vec3(.11,.047,.116);
    float fuzz=smoothNoise(p*74.)*.048+smoothNoise(p*22.)*.06;
    float tree=min(length((a-vec2(.09,.949))*vec2(.62,1.)),length((a-vec2(.084,.828))*vec2(1.,.54))+.038);
    tree=min(tree,length((a-vec2(.356,.814))*vec2(.88,1.))+.065);
    if(tree+fuzz<.198){
        float flowers=hash2(floor(p*139.));
        col=mix(vec3(.44,.101,.267),vec3(1.,.74,.787),smoothstep(.076,.207,tree+fuzz*.5)+.28*flowers);
    }
    for(int j=0;j<2;j++){
        vec2 z=vec2(p.x+.034*t+.042*sin(p.y*6.+t*.78),p.y+t*.068)*(10.+6.*float(j));
        vec2 id=floor(z);
        float seed=hash2(id+33.);
        vec2 leaf=fract(z)-.5;
        float rot=t*1.52+seed*28.;
        leaf=mat2(cos(rot),sin(rot),-sin(rot),cos(rot))*leaf;
        if(seed>.81 && length(leaf*vec2(1.,1.55+sin(rot)*.42))<.075)
            col=mix(col,vec3(1.,.82,.886),.88);
    }
    return col;
}
vec3 saturn(vec2 p,float t,float k) {
    float z=size.x<size.y?.74:1.;
    vec2 q=p/z;
    q.y+=.057;
    float r=length(q);
    vec3 col=vec3(.012,.017,.05);
    vec2 cloud=p*2.+vec2(.02*t,0);
    float dust=smoothNoise(cloud)+.51*smoothNoise(cloud*3.)+.23*smoothNoise(cloud*11.)+.115*smoothNoise(cloud*29.);
    col+=mix(vec3(.066,.32,.56),vec3(.443,.105,.51),.5+.5*sin(p.x*3.))*pow(max(0.,dust-.48),2.)*exp(-abs(p.y-p.x*.47)*3.1);
    col+=vec3(.87,.86,1.)*(stars(p,t)+.53*stars(p*1.86+91.,t));
    float angle=.282+.031*sin(t*.17);
    vec2 b=mat2(cos(angle),-sin(angle),sin(angle),cos(angle))*q;
    float ring=length(b*vec2(1.,4.7));
    float radius=.239;
    if(r<radius){
        vec3 n=vec3(b,sqrt(max(0.,radius*radius-r*r)))/radius;
        float u=asin(clamp(n.y,-1.,1.))+.017*sin(7.*n.x+t*.27+n.y*12.);
        float layer=.26*noise1(122.*u)+.69*ridge(u*18.+.03*t);
        float lit=max(0.,dot(n,normalize(vec3(-.86,.51,.18))));
        vec3 bands=mix(vec3(.09,.17,.40),vec3(.75,.875,1.),layer);
        bands=mix(bands,vec3(.99,.625,.371),smoothstep(.49,.73,layer));
        col=bands*(.063+lit*1.08)+vec3(.038,.055,.105);
        col*=1.-.53*exp(-abs(n.y-.206*n.z-.074)*12.);
    }
    col+=vec3(.26,.64,1.)*(.16+.84*smoothstep(-.1,.2,q.y-q.x))*exp(-abs(r-radius)*76.);
    if((r>=radius || b.y<0.) && ring>.303 && ring<.604){
        float fine=noise1(ring*640.);
        float opacity=(.47+.4*fine)*smoothstep(.303,.35,ring)*(1.-smoothstep(.49,.604,ring));
        if(abs(ring-.464)<.007 || abs(ring-.542)<.004)opacity*=.1;
        vec3 ice=mix(vec3(.386,.54,.91),vec3(1.,.833,.68),noise1(ring*43.));
        col=mix(col,ice*(.83+.28*fine),opacity);
    }
    vec2 moon=q-vec2(-.467+.035*cos(t*.27),.26+.034*sin(t*.27));
    if(length(moon)<.039)col=mix(vec3(.10,.12,.24),vec3(.875,.89,1.),smoothstep(.001,.043,moon.y-moon.x));
    return col;
}
// A sunset walk. Keep the centre of the meadow open for the puppy.
vec3 meadow(vec2 p,vec2 uv,float t,float k){
    float x=p.x, y=uv.y;
    vec2 sun=vec2((uv.x-.245)*size.x/k,(y-.565)*size.y/k);
    float r=length(sun);
    vec3 col=mix(vec3(1.,.51,.36),vec3(.39,.31,.59),smoothstep(.48,.82,y));
    col=mix(col,vec3(.055,.105,.27),smoothstep(.73,1.,y));
    col+=vec3(.52,.38,.16)*exp(-r*4.8);
    col+=vec3(.53,.63,.87)*stars(p,t)*smoothstep(.65,.94,y);
    if(r<.077)col=vec3(1.,.97,.75);
    if(y>.47 && y<.88){
        vec2 q=vec2(x-.009*t,y)*vec2(4.,28.);
        float cloud=.61*smoothNoise(q)+.26*smoothNoise(q*2.7)+.13*smoothNoise(q*6.);
        float opacity=smoothstep(.57,.72,cloud)*(1.-smoothstep(.63,.86,y));
        col=mix(col,vec3(1.,.65,.53),.55*opacity);
    }
    for(int j=0;j<3;j++){
        float f=float(j);
        float h=.408-.055*f+.045*cos(x*5.+4.*f)+.14*ridge(4.*x+7.*f);
        if(y<h){
            col=mix(vec3(.58,.32,.46),vec3(.135,.16,.32),f*.5);
            col+=vec3(.34,.18,.09)*exp(-abs(sun.x)*4.-f*.6);
            col+=vec3(.11,.075,.09)*smoothstep(.0,.11,h-y);
        }
    }
    float hill=.31+.026*cos(x*6.+1.)+.052*ridge(3.*x);
    if(y<hill+.08 && pineLine(x*58.,(y-hill)*12.,7.)>0.)
        col=vec3(.085,.18,.24)+vec3(.19,.084,.041)*exp(-abs(sun.x)*5.);
    float ground=.325-.034*cos(5.*x)+.057*ridge(2.*x);
    if(y<ground){
        float depth=1.-y/ground;
        vec2 field=vec2(x,y);
        float grass=smoothNoise(field*vec2(32.,115.)+t*.13);
        col=mix(vec3(.27,.42,.29),vec3(.018,.075,.14),sqrt(depth));
        col+=vec3(.44,.21,.08)*exp(-abs(sun.x)*4.-depth*4.);
        col+=vec3(.11,.16,.09)*(grass-.45);
        for(int j=0;j<2;j++){
            float layer=float(j);
            vec2 grid=p*(layer==0.?27.:15.);
            vec2 id=floor(grid+layer*7.3);
            float seed=hash2(id);
            if(seed<.68 || (j==1 && depth<.57))continue;
            vec2 q=fract(grid+layer*7.3)-.5;
            q-=.38*vec2(hash2(id-21.),hash2(id+3.))-.19;
            q.x+=.07*sin(1.7*t+seed*57.+x*3.);
            float d=length(q);
            if(d>.20)continue;
            float a=atan(q.y,q.x+.00001);
            float radius=(.087+.035*cos(a*5.))*(.45+depth);
            if(d<radius)col=d<radius*.42?vec3(1.,.67,.16):
                mix(vec3(.99,.88,.71),vec3(.99,.37,.45),step(.88,seed));
        }
    }
    if(y<.115){
        float blade=x*196.+y*(13.*sin(4.*x+t*1.6)+7.);
        float h=hash2(vec2(floor(blade),3.))*.115;
        if(abs(fract(blade)-.5)<(h-y)*3.)col=vec3(.025,.061,.113);
    }
    return col;
}

vec3 garden(vec2 p,vec2 uv,float t,float k) {
    vec3 col=mix(vec3(.041,.18,.176),vec3(.036,.054,.151),uv.y);
    col+=vec3(.065,.195,.214)*exp(-length(p*vec2(1.3,1.2))*2.7);
    col+=vec3(.64,.82,.95)*stars(p,t)*smoothstep(.26,.92,uv.y);
    vec2 m=vec2((uv.x-.794)*size.x/k,(uv.y-.735)*size.y/k);
    col+=vec3(.29,.26,.12)*exp(-length(m)*10.);
    if(length(m)<.079 && length(m-vec2(.032,.024))>.069)col=vec3(1.,.942,.714);
    for(int j=0;j<4;j++){
        float f=float(j);
        float h=.316-f*.061+.065*sin(p.x*4.+f*1.6)+.06*ridge(p.x*4.+8.*f);
        if(pineLine(p.x*(68.-9.*f),(uv.y-h)*(23.-3.*f),4.+f)>0.)
            col=mix(vec3(.068,.262,.256),vec3(.025,.088,.129),f*.32);
    }
    for(int j=0;j<2;j++){
        vec2 g=p*(5.+float(j)*3.);
        vec2 id=floor(g);
        float f=hash2(id);
        vec2 q=fract(g)-.5-.33*vec2(sin(t*.83+f*62.),cos(t+f*10.));
        float a=(.6+.4*sin(2.*t+f*50.))*step(.50,f);
        col+=vec3(.97,.84,.27)*a*(exp(-length(q)*22.)+exp(-length(q)*104.));
    }
    if(uv.y<.17){
        vec2 blade=vec2(p.x*140.,uv.y*16.);
        float seed=hash2(vec2(floor(blade.x),3.));
        if(blade.y<seed*1.4 && abs(fract(blade.x+.14*blade.y*sin(t+seed*9.))-.5)<.2)col=vec3(.015,.056,.084);
    }
    return col;
}

void main() {
    vec2 xy=gl_FragCoord.xy;
    float k=min(size.x,size.y);
    vec2 uv=xy/size;
    vec2 p=(xy-size*.5)/k;
    float md=length(xy-mouse)/k;
    float pulse=exp(-md*18.)*(.4+.3*cos(md*144.-time*4.));
    vec2 tile=k<800.?vec2(5.,9.):vec2(8.,14.);
    vec3 c;
    if(mode==11) c=singularity(p,k,pulse,time,tile);
    else {
        if(mode==9)c=fjord(p,uv,k,pulse,time);
        else if(mode==10)c=outrun(p,uv,k,pulse,time);
        else if(mode==12)c=metropolis(p,uv,time,k);
        else if(mode==13)c=blossom(p,uv,time,k);
        else if(mode==14)c=saturn(p,time,k);
        else if(mode==16)c=meadow(p,uv,time,k);
        else c=garden(p,uv,time,k);
        if(mode>=12)c+=pulse*vec3(.23,.41,.42);
        float val=dot(c,vec3(.28,.55,.17));
        float ink=ascii(xy,tile,pow(clamp(val*1.42,0.,1.),.74));
        float amount=mode==16 ? asciiMix*asciiMix : asciiMix;
        c=mix(c,c*(.18+1.6*ink)+.12*ink,amount);
    }
    c*=1.-.23*dot(uv-.5,uv-.5);
    if(overlay){
        vec2 at=floor(xy/vec2(10,18))-floor((size/vec2(10,18)-vec2(80,24))*.5);
        if(all(greaterThanEqual(at,vec2(0))) && at.x<80. && at.y<24.){
            int g=int(texelFetch(drawing,ivec2(at.x,23.-at.y),0).r);
            if(g>0)c=mix(c*.21,vec3(1.,.89,.63),glyphAt(xy,vec2(10,18),g));
        }
    }
    if(widgets>0){
        vec2 anchor=(size.x<size.y)?vec2(.5,.835):vec2(.5,.82);
        if(mode==11 && size.x>size.y)anchor=vec2(.5,.145);
        vec2 st=(uv-anchor)*size/k/vec2(.41,.195)+.5;
        st.y=1.-st.y;
        if(all(greaterThan(st,vec2(0))) && all(lessThan(st,vec2(1)))){
            c*=1.-.33*(1.-smoothstep(.04,.48,length(st-.5)));
            vec4 mask=texture(clockFace,st);
            vec3 fg=mode==11?vec3(1.,.845,.66):vec3(.93,.975,1.);
            c=c*(1.-mask.a)+mask.rgb*fg;
        }
    }
    if(mode==15 || mode==16){
        vec2 pixel=vec2(xy.x,size.y-xy.y);
        float scale=k/900.;
        if(firefly.z>0.){
            float d=length(pixel/scale-firefly.xy);
            c+=vec3(1.,.88,.32)*smoothstep(0.,.3,firefly.z)*(exp(-d*.085)+1.-smoothstep(2.,4.,d));
        }
        vec2 local=pixel-round(petCenter.xy*scale);
        vec2 shadow=(local/scale-vec2(0.,36.))/vec2(47.,7.);
        c*=1.-.56*(1.-smoothstep(.2,1.,length(shadow)))*(1.-petCenter.z/65.);
        ivec2 dims=textureSize(petTex,0);
        float pitch=petCenter.w*scale;
        vec2 at=(local+vec2(0.,round(petCenter.z*scale)))/pitch+.5*vec2(dims);
        ivec2 cell=ivec2(floor(at));
        if(all(greaterThanEqual(cell,ivec2(0))) && all(lessThan(cell,dims))){
            vec4 symbol=texelFetch(petTex,cell,0);
            float index=round(symbol.a*255.);
            if(index>0.){
                vec2 offset=vec2(fract(at.x),1.-fract(at.y));
                float ink=textureLod(atlas,(vec2(index,0.)+offset)/vec2(95.,1.),0.).r;
                c=symbol.rgb*mix(1.,.84+.32*ink,smoothstep(2.,6.,pitch));
            }
        }
    }
    color=vec4(c,1.);
}
)";

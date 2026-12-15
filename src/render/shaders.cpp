#include "render/shaders.h"

// OpenGL 3.3 renderer. One sun map is cached for the entire block, a second
// tighter map follows moving objects. Water samples a reflected camera pass.
const char* const worldVS = R"GLSL(#version 330 core
layout(location=0) in vec3 pos;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 color;
layout(location=3) in float material;
layout(location=4) in vec3 origin;
layout(location=5) in mat3 basis;
uniform bool instanced;
uniform mat4 vp;
uniform vec3 eye;
uniform vec2 depthMap;
out vec3 p, n, albedo;
flat out int mat;
void main(){
    p=instanced?origin+basis*pos:pos;
    n=instanced?basis*normal:normal;
    albedo=color;mat=int(material+.5);
    // Project relative to the camera. Compute depth from the same view-space
    // distance used by the perspective divide, even kilometers from the origin.
    gl_Position=vp*vec4(p-eye,1);
    gl_Position.z=gl_Position.w*depthMap.x+depthMap.y;
}
)GLSL";

const char* const shadowVS = R"GLSL(#version 330 core
layout(location=0) in vec3 pos;
layout(location=3) in float surface;
layout(location=4) in vec3 origin;
layout(location=5) in mat3 basis;
uniform bool instanced;
uniform mat4 vp;
void main(){
    gl_Position=vp*vec4(instanced?origin+basis*pos:pos,1);
    if(surface==11.||surface==18.||surface==19.)gl_Position=vec4(2,2,2,1);
}
)GLSL";

const char* const shadowFS = R"GLSL(#version 330 core
void main(){}
)GLSL";

const char* const worldFS = R"GLSL(#version 330 core
in vec3 p, n, albedo;
flat in int mat;
out vec4 frag;
uniform vec3 eye,sun;
uniform vec3 sunTint,fogTint;
uniform float time,sunAmt,ambientDay,nightAmt,fogDensity;
uniform vec3 carPos,carDir;
uniform float carAmt;
uniform vec4 lampPos[8];
uniform int lampCount;
// NPC headlights: position, forward direction packed as a second vec4,
// and (range, strength) in the direction's w. Nearest few vehicles only.
uniform vec4 beamPos[12];
uniform vec4 beamDir[12];
uniform int beamCount;
uniform mat4 lightVP,motionVP,reflectVP;
uniform sampler2DShadow lightTex,motionTex;
uniform sampler2D noiseTex,mirrorTex;
uniform int reflecting;
float sat(float q){return clamp(q,0.,1.);}
float texNoise(vec2 p){return texture(noiseTex,p/256.).r;}
float hash(vec2 p){return fract(52.982*fract(dot(p,vec2(.06711056,.00583715))));}
float shadows(sampler2DShadow tex,mat4 proj,vec3 q,float bias,float px){
    vec3 u=(proj*vec4(q,1)).xyz*.5+.5;
    if(max(abs(u.x-.5),abs(u.y-.5))>.499)return 1.;
    u.z-=bias;
    vec2 jitter=vec2(.42,.83)*px;
    return .25*(texture(tex,u+vec3(jitter,0))+texture(tex,u-vec3(jitter,0))+
        texture(tex,u+vec3(jitter.y,-jitter.x,0))+texture(tex,u-vec3(jitter.y,-jitter.x,0)));
}
float seam(vec2 uv,float w){
    vec2 u=abs(fract(uv)-.5),aa=min(fwidth(uv),vec2(.17));
    vec2 l=smoothstep(vec2(.5-w)-aa*.55,vec2(.5-w)+aa*.55+.0001,u);
    return max(l.x,l.y);
}
void main(){
    if(reflecting!=0&&p.y<.035)discard;
    if(mat==11){
        float t=max(0.,1.-dot(n.xy,n.xy));
        if(max(albedo.r,albedo.b)>1.0){
            frag=vec4(albedo,.42*t*t);
            return;
        }
        frag=vec4(albedo*.46,.64*t*t);return;
    }
    vec3 N=normalize(n),V=eye-p;
    float dist=length(V);V/=max(dist,.0001);
    if(dot(N,V)<0.)N=-N;
    vec3 c=albedo;vec2 uv=abs(N.y)>.68?p.xz:(abs(N.x)>.65?p.zy:p.xy);
    float gloss=0.,shine=29.,emit=0.;
    if(mat==26){
        vec2 dir=vec2(N.z,-N.x);
        float x=dot(p.xz,dir);
        float moving=fract((x-time*2.6)*.044);
        vec3 band=mix(vec3(.975,.28,.05),vec3(.09,.875,.876),step(.5,moving));
        float mask=smoothstep(.42,.46,abs(fract(x*.83+p.y*1.9-time*3.)-.5));
        frag=vec4(mix(band,vec3(.084,.09,.095),mask)*(.76+.23*texNoise(floor(uv*23.))),1);return;
    }
    if(mat>=21&&mat<=24){
        vec2 uv2=vec2(dot(p.xz,vec2(N.z,-N.x)),p.y);
        float floorH=mat==21?3.09:mat==22?3.89:3.62;
        float span=mat==21?2.53:mat==22?1.94:1.66;
        vec2 a=vec2(uv2.x/span,(p.y-4.53)/floorH);
        vec2 b=fract(a); vec2 q=abs(b-.5);
        float room=texNoise(floor(a)+.5);
        float glass=(mat==21?.233:mat==22?.316:.444);
        float sill=(mat==21?.326:mat==22?.363:.411);
        float v=max((q.x-glass)*span,(q.y-sill)*floorH);
        // A scatter of windows is lit after dark (#17).
        if(nightAmt>.02&&v<-.03){
            vec2 cell=floor(a);
            float pick=hash(cell+vec2(3.7,8.1));
            if(pick>.56)emit=(.5+.5*hash(cell+vec2(7.3,1.9)))*nightAmt*(mat==23?.32:.92);
        }
        if(mat==21){
            vec2 br=uv2*vec2(3.47,8.67);br.x+=.5*mod(floor(br.y),2.);
            c*=.862+.23*texNoise(floor(br)+.5)+.17*seam(br,.063)*(1.-smoothstep(15.,57.,dist));
        }else if(mat==22){
            c*=.96+.06*texNoise(uv2*vec2(1.4,.29))+.12*step(.429,q.x)-.16*step(.307,q.x)*step(q.x,.38);
        }else if(mat==23)c*=vec3(.55,.66,.78);
        else c*=.869+.14*texNoise(floor(uv2*vec2(.5,1.6))+.5);
        c*=1.-.21*smoothstep(.456,.5,q.y);
        if(p.y<4.52){
            vec2 g=fract(vec2(uv2.x/1.9,p.y/4.63))-.5;
            v=max(abs(g.x)-.436,abs(g.y)-.39)*2.;
            if(mat==21&&v>-.05)c*=.817;
        }
        float edge=clamp(fwidth(v)*.6,.008,.16);
        vec3 r=reflect(-V,N);
        float city=.24*texNoise(floor(r.xz*16.+uv2.x*.006)+.5);
        vec3 gls=mix(vec3(.095,.149,.209),vec3(.453,.62,.765),smoothstep(.05,.48,r.y-city));
        gls+=.084*texNoise(uv2*.25+r.xz*4.)+.09*(room-.58);
        if(mat!=23)gls*=.82;
        gls*=1.-.44*(1.-smoothstep(.0,.018,abs(b.y-.5)))*step(dist,103.);
        if(room>.738)gls=mix(gls,vec3(.835,.754,.54),room>.951?.89:.35);
        if(mat==21&&q.x<glass+.061&&b.y<.183&&b.y>.123)c=vec3(.675,.616,.542);
        c=mix(c,vec3(.053,.085,.115),1.-smoothstep(.0,.058,v));
        c=mix(c,gls,1.-smoothstep(-edge,edge,v+.046));
        gloss=.19;shine=62.;
    }else if(mat==25){
        vec2 led=vec2(dot(p.xz,vec2(N.z,-N.x)),p.y)*3.5;
        float fade=1.-smoothstep(.14,.68,max(fwidth(led.x),fwidth(led.y)));
        vec2 e=abs(fract(led)-.5);
        c*=.94+fade*(.16*texNoise(floor(led)+.5)-.05-.19*smoothstep(.39,.5,max(e.x,e.y)));
        frag=vec4(c,1.);return;
    }else if(mat==1){

        vec2 q=uv*vec2(2.56,5.1);
        q.x+=.5*mod(floor(q.y),2.);
        float mortar=seam(q,.042)*(1.-smoothstep(13.,42.,dist));
        c*=.86+.23*texNoise(floor(q)+.5)+.145*(texNoise(uv*22.)-.5);
        c=mix(c,vec3(.75,.623,.526),mortar*.52);
        c*=.84+.22*texNoise(uv*1.53);
    }else if(mat==2){
        float v=texNoise(uv*.47),b=texNoise(uv*3.35),g=texNoise(uv*143.);
        c*=.736+.23*v+.21*b+.43*(g-.5)+.2*(texNoise(uv*31.)-.5);
        c*=1.-.088*seam(uv/5.2,.0026);
        c*=.87+.13*smoothstep(0.,1.5,abs(abs(uv.x)-5.71));
        gloss=.041+.069*v;
    }else if(mat==3||mat==4){
        c*=.816+texNoise(uv*.69)*.167+texNoise(uv*10.)*.14+.17*(texNoise(uv*111.)-.5);
        if(mat==4){
            vec2 q=uv/1.67;
            c*=.93+.11*texNoise(floor(q)+.5);
            c*=1.-.36*seam(q,.006)-.06*seam(q,.018);
        }
        gloss=.032;
    }else if(mat==5){
        vec3 r=reflect(-V,N);
        float k=step(texNoise(r.xz*18.),r.y*1.9+.24);
        c=mix(c,c*vec3(.82,1.06,1.2)+vec3(.18,.22,.28),.12+k*.45);
        c+=.07*texNoise(r.xy*12.);gloss=.58;shine=75.;
    }else if(mat==6){
        gloss=.56;shine=50.;
        vec3 r=reflect(-V,N);
        c*=.81+.35*smoothstep(-.19,.41,r.y);
        c+=vec3(.14,.15,.17)*smoothstep(.43,.79,r.y);
    }else if(mat==16||mat==17){
        vec3 r=reflect(-V,N);
        float city=step(.53,texNoise(floor(r.xz*13.)+.37));
        float band=smoothstep(-.15,.09,r.y-.14*city);
        float skyLine=smoothstep(.065,.32,r.y-.12*city);
        vec3 reflected=mix(vec3(.064,.078,.115),vec3(.34,.434,.57),band);
        reflected=mix(reflected,vec3(.89,.88,.819),.56*skyLine);
        if(mat==16){
            c=c*(.82+.21*band)+.13*reflected;
            gloss=.84;shine=117.;
        }else{
            c=.37*c+.57*reflected;
            c+=.07*smoothstep(.12,.15,r.y)*(1.-smoothstep(.16,.18,r.y));
            gloss=.64;shine=99.;
        }
    }else if(mat==7){
        vec2 q=uv*vec2(2.3,37.);
        c*=.84+.21*texNoise(q)+.12*texNoise(uv*5.)-.28*seam(uv*vec2(.76,2.1),.009);
        gloss=.041;
    }else if(mat==8||mat==18){
        frag=vec4(c*(mat==18?1.25:1.12),1);return;
    }else if(mat==9||mat==10||mat==20){
        vec2 u=p.xz;
        vec2 ripple=vec2(texNoise(u*3.6+time*.67),texNoise(u*6.5-time*.68))-.5;
        ripple+=.21*(vec2(sin(p.z*38.+time*3.),cos(p.x*23.-time*2.)));
        vec4 rp=reflectVP*vec4(p,1);
        vec2 tc=rp.xy/rp.w*.5+.5;
        vec3 refl=texture(mirrorTex,clamp(tc+ripple*(mat==10?.042:.017),.003,.997)).rgb;
        float f=pow(1.-sat(V.y),3.);
        vec3 tint=mat==10?vec3(.13,.55,.57):vec3(.19,.24,.31);
        float highlight=pow(sat(dot(reflect(-sun,normalize(N+vec3(ripple.x,0,ripple.y)*.32)),V)),144.);
        if(mat==20){
            float wave=sin(u.x*1.7+texNoise(u*.57+time*.21)*6.+time*1.4)+sin(u.y*2.04-time);
            refl=texture(mirrorTex,clamp(tc+vec2(wave*.011,ripple.y*.071),.002,.998)).rgb;
            vec3 river=mix(vec3(.105,.362,.46),refl,.24+.37*f);
            river+=.085*wave+.35*highlight+.44*smoothstep(1.68,2.,wave)*texNoise(2.*u);
            frag=vec4(mix(river,vec3(.68,.76,.83),smoothstep(90.,310.,dist)),1);return;
        }
        vec3 water=mix(tint,refl,mat==9?.4+.48*f:.26+.51*f);
        frag=vec4(water+.55*highlight+.041*ripple.x,mat==9?.92:.99);return;
    }else if(mat==12||mat==13){
        c*=.967+.073*texNoise(uv*305.);gloss=mat==13?.071:.023;
    }else if(mat==14||mat==15){
        c*=.78+.32*texNoise(uv*6.);
    }else if(mat==19){
        float k=texNoise(uv*43.);
        if(abs(N.y)>.79&&k<.145)discard;
        c*=.923+.135*k;
    }
    float nd=sat(dot(N,sun));
    float sh=shadows(lightTex,lightVP,p+N*.035,.00013+.00016*(1.-nd),1./4096.);
    if(reflecting==0)sh*=shadows(motionTex,motionVP,p+N*.008,.000041+.000041*(1.-nd),1./2048.);
    float fres=pow(1.-sat(dot(N,V)),3.);
    float spec=pow(sat(dot(normalize(V+sun),N)),shine)*gloss;
    vec3 sky=vec3(.61,.678,.823)*(.83+.17*N.y)*mix(1.,ambientDay,.85);
    vec3 fill=vec3(.154,.102,.092)*(.59-.43*N.y)+vec3(.038,.05,.069)*sat(dot(N,-sun));
    vec3 light=sky*mix(.18,1.,ambientDay+.12)+fill+sunTint*vec3(.606,.475,.29)*nd*sh*sunAmt;
    light+=vec3(.10,.13,.20)*nightAmt;
    // Warm pools under the nearest street lamps (#17).
    float up=sat(N.y*.7+.4);
    for(int i=0;i<8;i++){
        if(i>=lampCount)break;
        float d=length(lampPos[i].xz-p.xz);
        float att=sat(1.-d/lampPos[i].w);
        light+=vec3(1.,.72,.42)*(att*att*up*.72*nightAmt);
    }
    // Headlights throw a cone along the vehicle's nose (#17).
    {
        vec3 ch=p-carPos;
        float along=dot(ch,carDir);
        float sideLen=length(ch-carDir*along);
        float beam=sat(1.-sideLen/(.72+along*.3))*step(0.,along)*sat(1.-along/28.);
        light+=vec3(.98,.95,.86)*beam*(.85*carAmt)*(.22+.78*nightAmt);
    }
    // Traffic and motorcycles throw the same cone (#34): it falls on the
    // road and on whatever stands in front of the vehicle.
    {
        float beamAmt=.22+.78*nightAmt;
        for(int i=0;i<12;i++){
            if(i>=beamCount)break;
            vec3 dir=beamDir[i].xyz;
            vec3 ch=p-beamPos[i].xyz;
            float along=dot(ch,dir);
            float range=beamDir[i].w;
            if(along<0.||along>range)continue;
            float sideLen=length(ch-dir*along);
            float beam=sat(1.-sideLen/(.72+along*.3))*sat(1.-along/range);
            light+=vec3(.98,.95,.86)*beam*(.8*beamPos[i].w)*beamAmt;
        }
    }
    if(mat==15)light+=.09;
    vec3 rgb=c*light+spec*vec3(1.,.9,.69)*sh+vec3(.112,.138,.16)*fres*(gloss+.115);
    rgb+=emit*vec3(1.,.79,.47);
    float cameraH=smoothstep(32.,184.,abs(eye.y));
    float fog=1.-exp(-pow(max(dist-5.,0.)*mix(p.z< -134.?.00332:.0065,.00084,cameraH)*fogDensity,1.46));
    fog+=p.z< -134.?.105*smoothstep(274.,670.,dist):.15*smoothstep(118.,290.,dist);
    fog+=cameraH*.55*smoothstep(856.,1130.,dist);
    vec3 haze=mix(fogTint,vec3(1.,.848,.687)*(0.25+0.75*sunAmt),pow(sat(dot(-V,sun)),4.));
    rgb=mix(rgb,haze,min(.934,fog));
    frag=vec4(rgb,1.);
}
)GLSL";

const char* const screenVS = R"GLSL(#version 330 core
out vec2 uv;
void main(){uv=vec2(gl_VertexID==1?2.:0.,gl_VertexID==2?2.:0.);gl_Position=vec4(uv*2.-1.,1.,1.);}
)GLSL";

const char* const skyFS = R"GLSL(#version 330 core
in vec2 uv;out vec4 frag;
uniform vec3 ahead,side,up,sun;
uniform vec3 skyZenith,skyHorizon;
uniform float time,shift,nightAmt;
uniform sampler2D noiseTex;
float clouds(vec2 p){
    float v=.45*texture(noiseTex,p*.0039).x;
    v+=.29*texture(noiseTex,p*.0097).x;
    v+=.15*texture(noiseTex,p*.0234).x;
    return v+.11*texture(noiseTex,p*.058).x;
}
void main(){
    vec3 d=normalize(ahead+(uv.x*2.-1.-shift)*side+(uv.y*2.-1.)*up);
    float v=max(0.,d.y);
    vec3 c=mix(skyHorizon,skyZenith,smoothstep(.024,.73,pow(v,.76)));
    float g=max(0.,dot(d,sun));
    vec2 p=d.xz/max(.043,v)*4.+vec2(.053*time,0.);
    c=mix(c,vec3(1.,.961,.891),smoothstep(.519,.74,clouds(p))*smoothstep(.018,.4,v)*.86);
    c+=vec3(1.,.81,.52)*(.3*pow(g,8.)+.7*pow(g,160.)+.88*smoothstep(.9983,.9988,g))*(1.-nightAmt*.85);
    if(nightAmt>.02){
        vec2 sp=d.xz/max(.12,v)*22.;
        vec2 cell=floor(sp);
        float h=fract(sin(dot(cell,vec2(12.9898,78.233)))*43758.5453);
        float star=step(.9972,h)*smoothstep(.15,.5,v);
        c+=vec3(.85,.9,1.)*star*nightAmt*1.4;
        vec3 moonDir=normalize(vec3(-sun.x,abs(sun.y)*.8+.35,-sun.z));
        float mg=max(0.,dot(d,moonDir));
        c+=vec3(.75,.82,.95)*nightAmt*(.35*pow(mg,24.)+.9*smoothstep(.9992,.9997,mg));
    }
    frag=vec4(c,1);
}
)GLSL";

const char* const postFS = R"GLSL(#version 330 core
in vec2 uv;out vec4 frag;
uniform sampler2D scene,depths;
uniform vec2 pixel;
uniform float focus,blur,clock;
uniform vec2 depthMap;
float distanceAt(vec2 p){return depthMap.y/(2.*texture(depths,p).r-1.-depthMap.x);}
void main(){
    float z=distanceAt(uv);
    vec3 col=texture(scene,uv).rgb;
    vec2 q=uv-.5;
    float radius=blur*smoothstep(.23,1.76,abs(z-focus));
    if(radius>.24){
        vec3 sum=col;
        float w=1.;
        vec2 dir=vec2(1,0);
        for(int i=1;i<21;i++){
            dir=mat2(-.73737,.67549,-.67549,-.73737)*dir;
            vec2 p=uv+pixel*dir*radius*sqrt(float(i)*.05);
            float k=smoothstep(.11,.8,abs(distanceAt(p)-focus));
            sum+=texture(scene,p).rgb*k;w+=k;
        }
        col=sum/w;
    }
    // Local contrast, slight warm print stock and a small amount of dither.
    float l=dot(col,vec3(.21,.69,.1));
    col=mix(vec3(l),col,1.108);
    col=(col-.39)*1.061+.39;
    col=col*vec3(1.023,.997,.979)+vec3(.0,.002,.015);
    col*=1.-.35*dot(q,q);
    float g=fract(52.982*fract(dot(gl_FragCoord.xy+clock,vec2(.06711056,.00583715))));
    frag=vec4(col+(g-.5)*.018,1.);
}
)GLSL";

const char* const uiVS = R"GLSL(#version 330 core
layout(location=0) in vec3 pos;layout(location=2) in vec3 col;layout(location=3) in float alpha;
uniform vec2 size;
out vec4 color;
void main(){
    gl_Position=vec4(pos.x*2./size.x-1.,1.-pos.y*2./size.y,0,1);
    color=vec4(col,alpha);
}
)GLSL";

const char* const uiFS = R"GLSL(#version 330 core
in vec4 color;out vec4 frag;void main(){frag=color;}
)GLSL";

#version 450
// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 2 effects ==== (Classic Look; assets/skate2_postfx.hpp makes the constants) Skate 2's bloom levels and lens ghosts, RECOVERED from
// the pixel programs inside its default.xex: blur 0x822027E0, combine 0x82207230, ghosts 0x82206DE8. Its other passes are programs this port
// has already: the bright pass and the downsample are bloom.frag's stages 0 and 1, the composite its stage 5 (x 1.41, + bloom, the cube), the
// lens with its vignette fisheye.frag. The targets are 8-bit as the game's: every pass ends in 0..1.
layout(binding=0) uniform sampler2D source;
layout(binding=1) uniform sampler2D low;
layout(push_constant) uniform Params {vec4 metrics;vec4 settings[6];} pc; // Skate2PostPush: the target's size and the stage; per stage
layout(location=0) out vec4 result;
// Stage 3: the light meter's 32 x 16 picture, the mean of the bright pass's alpha (0x822022E8 writes the brightness there, 0x82206090 averages
// it down, 0x82325A48 reads it).
float gaussian(float x){return exp(-x*x/18.0)/(sqrt(6.28318530718)*3.0);}
// The game's 17 Gaussian taps (sigma 3 of its level's texels) in nine bilinear fetches, k = (one of its texels along the pass in uv, the
// spacing in its texels, the pairs a side). HOST: on a level finer than the game's the same curve at every texel of ours (spacing < 1):
// its nine fetches alone would leave gaps, a dotted glow round a small light. Spacing 1 and four pairs are the game's.
vec3 blur(vec2 uv,vec4 k){
    vec3 c=texture(source,uv).rgb*(gaussian(0.0)*k.z);
    for(int i=1;i<=int(k.w);++i){
        float a=gaussian(float(2*i-1)*k.z)*k.z,b=gaussian(float(2*i)*k.z)*k.z,w=a+b;
        vec2 o=k.xy*((float(2*i)-a/w)*k.z);
        c+=(texture(source,uv+o).rgb+texture(source,uv-o).rgb)*w;
    }
    return c;
}
void main(){
    vec2 uv=gl_FragCoord.xy/pc.metrics.xy;int stage=int(pc.metrics.z);
    if(stage==0)result=vec4(blur(uv,pc.settings[0]),1.0);
    else if(stage==1){
        // the big level's second pass and the two levels together; the alpha keeps the ghosts of what is near the picture's edge away
        vec2 edge=clamp(abs(uv*2.0-1.0)-0.6,0.0,1.0);
        result=vec4(blur(uv,pc.settings[0])*pc.settings[1].x+texture(low,uv).rgb*pc.settings[1].y,1.0-clamp(length(edge)*5.0-1.0,0.0,1.0));
    }else if(stage==3){
        // two texels a side by one bilinear tap between them
        ivec2 size=textureSize(source,0),px=ivec2(gl_FragCoord.xy),from=px*size/ivec2(pc.metrics.xy),to=(px+1)*size/ivec2(pc.metrics.xy);
        float sum=0.0,taps=0.0;
        for(int y=from.y;y<to.y;y+=2)for(int x=from.x;x<to.x;x+=2){sum+=texture(source,vec2(x+1,y+1)/vec2(size)).a;taps+=1.0;}
        result=vec4(sum/max(taps,1.0));
    }else{
        vec3 ghosts=vec3(0.0);
        for(int i=0;i<6;++i){
            vec4 t=texture(source,(uv-0.5)*pc.settings[i].w+0.5);
            ghosts+=pc.settings[i].rgb*(dot(t.rgb,vec3(0.33))*t.a);
        }
        result=vec4(texture(source,uv).rgb+clamp(ghosts,0.0,1.0),1.0);
    }
}

// FidelityFX Super Resolution Sample
//
// Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved.
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files(the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and / or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions :
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// FSR 1 FP32 EASU + RCAS adapted for GLSL ES, explicit texel loads instead of gathers.
static const char easuShader[] =
    "precision highp float;\n"
    "varying vec2 v_uv;\n"
    "uniform highp sampler2D u_scene;\n"
    "uniform vec2 u_size;\n"
    "uniform float u_sharp;\n"
    "float luma(vec3 a) { return dot(a,vec3(0.5,1.,0.5)); }\n"
    "void edge(inout vec2 dir,inout float len,float w,float a,float b,float c,float d,float e) {\n"
    "    vec2 v=vec2(d-b,e-a);\n"
    "    vec2 delta=max(abs(vec2(d,e)-c),abs(vec2(b,a)-c));\n"
    "    vec2 t=min(abs(v)/max(delta,vec2(0.00001)),vec2(1.));\n"
    "    dir+=v*w;\n"
    "    len+=dot(t,t)*w;\n"
    "}\n"
    "void tap(inout vec3 sum,inout float wt,vec2 off,vec2 dir,vec2 axis,float lob,vec3 rgb) {\n"
    "    vec2 p=vec2(dot(off,dir),dot(off,vec2(-dir.y,dir.x)))*axis;\n"
    "    float r=min(dot(p,p),1./lob);\n"
    "    float x=0.4*r-1., y=lob*r-1.;\n"
    "    float w=(1.5625*x*x-0.5625)*y*y;\n"
    "    sum+=rgb*w;\n"
    "    wt+=w;\n"
    "}\n"
    "void main() {\n"
    "    vec2 pos=v_uv*u_size-0.5, fpos=fract(pos), base=floor(pos)+0.5;\n"
    "    vec3 b=texture2D(u_scene,(base+vec2(0.,-1.))/u_size).rgb;\n"
    "    vec3 c=texture2D(u_scene,(base+vec2(1.,-1.))/u_size).rgb;\n"
    "    vec3 e=texture2D(u_scene,(base+vec2(-1.,0.))/u_size).rgb;\n"
    "    vec3 f=texture2D(u_scene,(base+vec2(0.,0.))/u_size).rgb;\n"
    "    vec3 g=texture2D(u_scene,(base+vec2(1.,0.))/u_size).rgb;\n"
    "    vec3 h=texture2D(u_scene,(base+vec2(2.,0.))/u_size).rgb;\n"
    "    vec3 i=texture2D(u_scene,(base+vec2(-1.,1.))/u_size).rgb;\n"
    "    vec3 j=texture2D(u_scene,(base+vec2(0.,1.))/u_size).rgb;\n"
    "    vec3 k=texture2D(u_scene,(base+vec2(1.,1.))/u_size).rgb;\n"
    "    vec3 l=texture2D(u_scene,(base+vec2(2.,1.))/u_size).rgb;\n"
    "    vec3 n=texture2D(u_scene,(base+vec2(0.,2.))/u_size).rgb;\n"
    "    vec3 o=texture2D(u_scene,(base+vec2(1.,2.))/u_size).rgb;\n"
    "    vec2 dir=vec2(0.);\n"
    "    float len=0.;\n"
    "    vec2 q=1.-fpos;\n"
    "    edge(dir,len,q.x*q.y,luma(b),luma(e),luma(f),luma(g),luma(j));\n"
    "    edge(dir,len,fpos.x*q.y,luma(c),luma(f),luma(g),luma(h),luma(k));\n"
    "    edge(dir,len,q.x*fpos.y,luma(f),luma(i),luma(j),luma(k),luma(n));\n"
    "    edge(dir,len,fpos.x*fpos.y,luma(g),luma(j),luma(k),luma(l),luma(o));\n"
    "    dir=dot(dir,dir)<1./32768.?vec2(1.,0.):normalize(dir);\n"
    "    len*=0.5;\n"
    "    len*=len;\n"
    "    float stretch=1./max(abs(dir.x),abs(dir.y));\n"
    "    vec2 axis=vec2(1.+(stretch-1.)*len,1.-0.5*len);\n"
    "    float lob=0.5-0.29*len,wt=0.;\n"
    "    vec3 sum=vec3(0.);\n"
    "    tap(sum,wt,vec2(0.,-1.)-fpos,dir,axis,lob,b);\n"
    "    tap(sum,wt,vec2(1.,-1.)-fpos,dir,axis,lob,c);\n"
    "    tap(sum,wt,vec2(-1.,0.)-fpos,dir,axis,lob,e);\n"
    "    tap(sum,wt,vec2(0.,0.)-fpos,dir,axis,lob,f);\n"
    "    tap(sum,wt,vec2(1.,0.)-fpos,dir,axis,lob,g);\n"
    "    tap(sum,wt,vec2(2.,0.)-fpos,dir,axis,lob,h);\n"
    "    tap(sum,wt,vec2(-1.,1.)-fpos,dir,axis,lob,i);\n"
    "    tap(sum,wt,vec2(0.,1.)-fpos,dir,axis,lob,j);\n"
    "    tap(sum,wt,vec2(1.,1.)-fpos,dir,axis,lob,k);\n"
    "    tap(sum,wt,vec2(2.,1.)-fpos,dir,axis,lob,l);\n"
    "    tap(sum,wt,vec2(0.,2.)-fpos,dir,axis,lob,n);\n"
    "    tap(sum,wt,vec2(1.,2.)-fpos,dir,axis,lob,o);\n"
    "    vec3 lo=min(min(f,g),min(j,k)),hi=max(max(f,g),max(j,k));\n"
    // Bound negative lobes on aliased foliage / wires at low source resolution.
    "    vec3 linearRGB=mix(mix(f,g,fpos.x),mix(j,k,fpos.x),fpos.y);\n"
    "    float risk=(1.-smoothstep(540.,850.,u_size.y))*smoothstep(.12,.65,luma(hi-lo));\n"
    "    vec3 edgeRGB=clamp(sum/max(wt,.0001),lo,hi);\n"
    "    gl_FragColor=vec4(mix(linearRGB,edgeRGB,smoothstep(.02,.20,wt)*(1.-.45*risk)),1.);\n"
    "}\n";
static const char rcasShader[] =
    "precision highp float;\n"
    "varying vec2 v_uv;\n"
    "uniform highp sampler2D u_scene;\n"
    "uniform vec2 u_size;\n"
    "uniform float u_sharp;\n"
    "void main() {\n"
    "    vec2 x=vec2(1./u_size.x,0.),y=vec2(0.,1./u_size.y);\n"
    "    vec3 b=texture2D(u_scene,v_uv-y).rgb,d=texture2D(u_scene,v_uv-x).rgb;\n"
    "    vec3 e=texture2D(u_scene,v_uv).rgb;\n"
    "    vec3 f=texture2D(u_scene,v_uv+x).rgb,h=texture2D(u_scene,v_uv+y).rgb;\n"
    "    vec3 lo=min(min(b,d),min(f,h)),hi=max(max(b,d),max(f,h));\n"
    "    vec3 dark=min(lo,e)/max(4.*hi,vec3(0.00001));\n"
    "    vec3 light=(1.-max(hi,e))/max(4.*(1.-lo),vec3(0.00001));\n"
    "    vec3 limit=max(-dark,-light);\n"
    "    float lob=clamp(max(limit.r,max(limit.g,limit.b)),-0.1875,0.)*u_sharp;\n"
    // Suppress RCAS amplification of isolated pixels. Reuse the five existing taps.
    "    vec3 crossSum=b+d+f+h;\n"
    "    vec3 residual=abs(e-.25*crossSum);\n"
    "    lob*=1.-.85*smoothstep(.025,.18,max(residual.r,max(residual.g,residual.b)));\n"
    "    vec3 sharpened=(e+lob*crossSum)/(1.+4.*lob);\n"
    "    gl_FragColor=vec4(clamp(sharpened,min(e,lo),max(e,hi)),1.);\n"
    "}\n";
static const char sharpShader[] =
    "precision highp float;\n"
    "varying vec2 v_uv;\n"
    "uniform sampler2D u_scene;\n"
    "uniform vec2 u_size;\n"
    "uniform float u_sharp;\n"
    "void main() {\n"
    "    vec2 x=vec2(1./u_size.x,0.),y=vec2(0.,1./u_size.y);\n"
    "    vec3 b=texture2D(u_scene,v_uv-y).rgb,d=texture2D(u_scene,v_uv-x).rgb;\n"
    "    vec3 e=texture2D(u_scene,v_uv).rgb;\n"
    "    vec3 f=texture2D(u_scene,v_uv+x).rgb,h=texture2D(u_scene,v_uv+y).rgb;\n"
    "    vec3 lo=min(min(b,d),min(f,h)),hi=max(max(b,d),max(f,h));\n"
    "    vec3 detail=e-0.25*(b+d+f+h);\n"
    "    gl_FragColor=vec4(clamp(e+detail*u_sharp,min(e,lo),max(e,hi)),1.);\n"
    "}\n";

#ifndef NRS_CLOUDS_H
#define NRS_CLOUDS_H

#include "daylight.h"

#if NRS_CLOUDS

float nrsCloudDusk(float dayFactor) {
  return 1.0 - smoothstep(0.0, NRS_CLOUD_DUSK_RANGE, abs(dayFactor));
}

float nrsCloudNight(float dayFactor) {
  return 1.0 - smoothstep(-0.28, -0.04, dayFactor);
}

vec3 nrsCloudStageColor(float dayFactor, float sunsetSide, float rain, float shade) {
  vec3 lit = NRS_CLOUD_DAY_LIT_COL;
  vec3 shadow = NRS_CLOUD_DAY_SHADOW_COL;
  float dusk = nrsCloudDusk(dayFactor);
  float night = nrsCloudNight(dayFactor);

  if (rain > 0.5) {
    lit = NRS_CLOUD_RAIN_LIT_COL;
    shadow = NRS_CLOUD_RAIN_SHADOW_COL;
  } else if (night > 0.5) {
    lit = NRS_CLOUD_NIGHT_LIT_COL;
    shadow = NRS_CLOUD_NIGHT_SHADOW_COL;
  } else if (dusk > 0.01) {
    float sunset = smoothstep(0.25, 0.75, sunsetSide);
    lit = mix(NRS_CLOUD_SUNRISE_LIT_COL, NRS_CLOUD_SUNSET_LIT_COL, sunset);
    shadow = mix(NRS_CLOUD_SUNRISE_SHADOW_COL, NRS_CLOUD_SUNSET_SHADOW_COL, sunset);
  }
  return mix(shadow, lit, smoothstep(0.0, 1.0, shade));
}

vec3 nrsCloudPaint(vec3 col, float dayFactor, float sunsetSide, float rain) {
  float shade = saturate(nrsLuma(col)*0.75 + 0.25);
  vec3 stage = nrsCloudStageColor(dayFactor, sunsetSide, rain, shade);
  return mix(stage, col, 0.35)*NRS_CLOUD_BRIGHTNESS;
}

vec3 nrsCloudCyanEdge(vec3 col, float alpha, float dayFactor) {
  float edge = smoothstep(0.18, 0.0, alpha);
  float amount = mix(NRS_CLOUD_CYAN_EDGE_NIGHT, NRS_CLOUD_CYAN_EDGE_DAY,
                     saturate(dayFactor));
  return mix(col, NRS_CLOUD_CYAN_COL, edge*amount);
}

highp float nrsCloudDensity(highp vec2 p, float cover) {
  highp vec2 w = vec2(nrsNoise(p*0.7 + 11.0), nrsNoise(p*0.7 + 37.0)) - 0.5;
  p += w*0.55;
  highp float n = nrsFbm(p, NRS_CLOUD_OCTAVES);
  return smoothstep(cover - 0.04, cover + 0.30, n);
}

highp vec3 nrsSoftCloudLayers(
  highp vec3 sky, highp vec3 d, highp vec3 S, highp vec3 L, vec3 Lcol, vec3 amb,
  highp float time, float q, float rain
) {
  float dy = d.y;
  float cover = NRS_CLOUD_COVER - 0.28*rain;
  float sunsetSide = smoothstep(-0.15, 0.15, -S.x);
  highp vec3 outc = sky;

  highp float t = 1.0/(max(dy, 0.0) + 0.22);
  highp vec2 p = d.xz*t*NRS_CLOUD_SCALE + time*NRS_CLOUD_SPEED;
  highp float d1 = nrsCloudDensity(p, cover);
  float alpha = 0.0;

  float cosl = saturate(dot(d, L));
  highp vec3 cloud = vec3_splat(0.0);

  if (d1 > 0.002) {
    float trans = 0.7;
    if (q > 0.75) {
      highp vec2 toL = L.xz/max(L.y, 0.3);
      float s1 = nrsCloudDensity(p + toL*0.22, cover);
      float s2 = nrsCloudDensity(p + toL*0.50, cover);
      trans = exp(-1.7*(s1 + s2*0.8));
    }
    float silver = pow(cosl, 5.0)*(1.0 - d1)*1.2;
    vec3 lit = Lcol*(trans*(0.85 + silver*1.6));
    vec3 ambc = amb*((0.55 + 0.45*(1.0 - d1))*0.95);
    cloud = ambc + lit*0.9;
    cloud = mix(cloud, vec3_splat(nrsLuma(cloud))*vec3(0.95, 0.98, 1.05), rain*0.6);

    highp vec3 horc = nrsSkyBase(normalize(vec3(d.x, 0.02, d.z)), S, rain);
    float ap = pow(saturate(1.0 - dy*1.6), 3.0)*0.6;
    cloud = mix(cloud, horc*1.05, ap);

    alpha = (1.0 - exp(-3.2*d1))*smoothstep(0.0, 0.14, dy)*NRS_CLOUD_OPACITY;
    #if NRS_CLOUD_STYLE == 1
      alpha *= 0.85;
    #endif
    cloud = nrsCloudPaint(cloud, S.y, sunsetSide, rain);
    cloud = nrsCloudCyanEdge(cloud, alpha, S.y);
    outc = mix(outc, cloud, alpha);
  }

  if (NRS_CLOUD_LAYER2 > 0.001) {
    highp float t2 = 1.0/(max(dy, 0.0) + 0.42);
    highp vec2 p2 = d.xz*t2*(NRS_CLOUD_SCALE*1.7) + time*NRS_CLOUD_SPEED*0.55 + vec2(23.0, 71.0);
    float d2 = nrsCloudDensity(p2, cover + 0.12);
    if (d2 > 0.002) {
      float a2 = (1.0 - exp(-2.4*d2))*smoothstep(0.0, 0.20, dy)*NRS_CLOUD_LAYER2;
      vec3 c2 = mix(amb*0.9, Lcol*0.6, d2);
      c2 = nrsCloudPaint(c2, S.y, sunsetSide, rain);
      c2 = nrsCloudCyanEdge(c2, a2, S.y);
      outc = mix(outc, c2, a2*(1.0 - alpha*0.5));
    }
  }

  #if NRS_CIRRUS
    if (q > 0.75) {
      highp float t3 = 1.0/(max(dy, 0.0) + 0.30);
      highp vec2 c3 = vec2(d.x*t3*0.35 + time*0.01, d.z*t3*1.2 + time*0.005);
      float n3 = nrsFbm(c3, 4.0);
      float ci = smoothstep(0.50, 0.78, n3)*0.38*smoothstep(0.02, 0.25, dy);
      vec3 cic = amb*0.9 + Lcol*(0.5*(0.6 + 0.8*cosl));
      outc = mix(outc, cic, ci*(1.0 - alpha*0.7));
    }
  #endif

  return outc;
}

highp vec3 nrsReimaginedSky(
  highp vec3 sky, highp vec3 d, highp vec3 S, highp vec3 L, vec3 Lcol, vec3 amb,
  highp float time, float q, float rain
) {
  float dy = d.y;
  if (dy < 0.02) {
    return sky;
  }
  float cover = NRS_CLOUD_COVER - 0.28*rain;
  float sunsetSide = smoothstep(-0.15, 0.15, -S.x);
  highp vec3 acc = vec3_splat(0.0);
  float accA = 0.0;

  for (int i = 0; i < 6; i++) {
    float h = 0.04 + float(i)*0.10;
    highp float t = 1.0/(dy + h);
    highp vec2 p = d.xz*t*NRS_CLOUD_SCALE*0.85 + time*NRS_CLOUD_SPEED*0.8;
    float n = nrsCloudDensity(p + vec2(float(i)*7.0, float(i)*11.0), cover);
    float a = (1.0 - exp(-1.6*n))*0.22;
    vec3 c = nrsCloudPaint(amb + Lcol*(0.4 + 0.6*n), S.y, sunsetSide, rain);
    acc += c*a*(1.0 - accA);
    accA += a*(1.0 - accA);
  }

  acc /= max(accA, 0.001);
  acc = nrsCloudCyanEdge(acc, accA, S.y);
  float alpha = saturate(accA)*smoothstep(0.02, 0.18, dy)*NRS_CLOUD_OPACITY;
  return mix(sky, acc, alpha);
}

highp vec3 nrsPixelSky(
  highp vec3 sky, highp vec3 d, highp vec3 S, highp vec3 L, vec3 Lcol, vec3 amb,
  highp float time, float q, float rain
) {
  float dy = d.y;
  if (dy < 0.01) {
    return sky;
  }
  float cover = NRS_CLOUD_COVER - 0.28*rain;
  float sunsetSide = smoothstep(-0.15, 0.15, -S.x);
  highp float t = 1.0/(max(dy, 0.0) + 0.18);
  highp vec2 p = d.xz*t*NRS_CLOUD_SCALE*1.1 + time*NRS_CLOUD_SPEED;
  p = floor(p*18.0)/18.0;

  highp float n = nrsFbm(p, 3.0)*0.6 + nrsNoise(p*2.7 + 5.0)*0.4;
  float d1 = smoothstep(cover - 0.20, cover + 0.04, n);
  highp float n2 = nrsFbm(p + vec2(0.04, 0.04), 3.0)*0.6
                 + nrsNoise((p + vec2(0.04, 0.04))*2.7 + 5.0)*0.4;
  float shade = smoothstep(cover - 0.20, cover + 0.04, n2)*0.5 + 0.5;
  float alpha = d1*smoothstep(0.0, 0.12, dy)*NRS_CLOUD_OPACITY;

  vec3 cloud = mix(amb*0.8, Lcol*0.8, shade);
  cloud = nrsCloudPaint(cloud, S.y, sunsetSide, rain);
  cloud = nrsCloudCyanEdge(cloud, alpha, S.y);
  return mix(sky, cloud, alpha);
}

highp vec3 nrsCloudLayers(
  highp vec3 sky, highp vec3 d, highp vec3 S, highp vec3 L, vec3 Lcol, vec3 amb,
  highp float time, float q, float rain
) {
  #if NRS_CLOUD_STYLE == 2
    return nrsReimaginedSky(sky, d, S, L, Lcol, amb, time, q, rain);
  #elif NRS_CLOUD_STYLE == 4
    return nrsPixelSky(sky, d, S, L, Lcol, amb, time, q, rain);
  #else
    return nrsSoftCloudLayers(sky, d, S, L, Lcol, amb, time, q, rain);
  #endif
}

#else

highp vec3 nrsCloudLayers(
  highp vec3 sky, highp vec3 d, highp vec3 S, highp vec3 L, vec3 Lcol, vec3 amb,
  highp float time, float q, float rain
) {
  return sky;
}

#endif

#endif

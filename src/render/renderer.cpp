#include "render/renderer.h"

#include <cstdlib>

#include "render/mesh.h"
#include "render/shaders.h"
#include "render/street_view.h"
#include "world/subway.h"
#include "vehicles/car_model.h"
#include "world/props.h"
#include "world/skyline.h"

namespace {

GLuint program(const char* vs, const char* fs) {
    GLuint p = glCreateProgram();
    for (int i = 0; i < 2; i++) {
        GLuint s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        glShaderSource(s, 1, i ? &fs : &vs, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char error[4096];
            glGetShaderInfoLog(s, sizeof error, nullptr, error);
            fprintf(stderr, "Shader error %s\n", error);
            exit(1);
        }
        glAttachShader(p, s);
        glDeleteShader(s);
    }
    glLinkProgram(p);
    int ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char error[4096];
        glGetProgramInfoLog(p, sizeof error, nullptr, error);
        fprintf(stderr, "%s\n", error);
        exit(1);
    }
    return p;
}

}  // namespace

GLuint inUse = 0;

namespace {

void use(GLuint p) {
    glUseProgram(p);
    inUse = p;
}

void bindTex(const char* k, int index, GLuint tex) {
    glActiveTexture(GL_TEXTURE0 + index);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(loc(k), index);
}

}  // namespace

void VehiclePart::drawAll() {
    if (batches.empty()) return;
    GLint toggle = loc("instanced");
    glUniform1i(toggle, 1);
    for (auto* part : batches) {
        glBindVertexArray(part->vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, part->count, GLsizei(part->poses.size()));
    }
    glUniform1i(toggle, 0);
}

void Target::init(int width, int height, bool shadowMap, int aa) {
    if (width == w && height == h) return;
    if (fbo) {
        glDeleteFramebuffers(1, &fbo);
        if (samples) {
            glDeleteRenderbuffers(1, &tex);
            glDeleteRenderbuffers(1, &depth);
        } else {
            glDeleteTextures(1, &tex);
            glDeleteTextures(1, &depth);
        }
    }
    w = width;
    h = height;
    samples = aa;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    for (int d = shadowMap ? 1 : 0; d < 2; d++) {
        GLenum format = d ? GL_DEPTH_COMPONENT24 : GL_RGBA8,
               attach = d ? GL_DEPTH_ATTACHMENT : GL_COLOR_ATTACHMENT0;
        GLuint& name = d ? depth : tex;
        if (aa) {
            glGenRenderbuffers(1, &name);
            glBindRenderbuffer(GL_RENDERBUFFER, name);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, aa, format, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, attach, GL_RENDERBUFFER, name);
        } else {
            glGenTextures(1, &name);
            glBindTexture(GL_TEXTURE_2D, name);
            glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, d ? GL_DEPTH_COMPONENT : GL_RGBA,
                         d ? GL_UNSIGNED_INT : GL_UNSIGNED_BYTE, nullptr);
            for (GLenum p : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER})
                glTexParameteri(GL_TEXTURE_2D, p, d && !shadowMap ? GL_NEAREST : GL_LINEAR);
            for (GLenum p : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T})
                glTexParameteri(GL_TEXTURE_2D, p, GL_CLAMP_TO_EDGE);
            if (shadowMap) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, attach, GL_TEXTURE_2D, name, 0);
        }
    }
    if (shadowMap) {
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
    }
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "Framebuffer unsupported\n");
        exit(1);
    }
}

void Target::begin() {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

Renderer renderer;

void Renderer::init() {
    fprintf(stderr, "OpenGL: %s (%s)\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    world = program(worldVS, worldFS);
    shadow = program(shadowVS, shadowFS);
    post = program(screenVS, postFS);
    sky = program(screenVS, skyFS);
    ui = program(uiVS, uiFS);
    glGenVertexArrays(1, &blank);
    int samples;
    glGetIntegerv(GL_MAX_SAMPLES, &samples);
    aa = min(aa, samples);
    glGenTextures(1, &noise);
    glBindTexture(GL_TEXTURE_2D, noise);
    vector<unsigned char> data(256 * 256);
    for (auto& t : data) t = pick(256);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 256, 256, 0, GL_RED, GL_UNSIGNED_BYTE, data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    town.upload();
    skyline.upload();
    water.upload();
    fprintf(stderr, "World: %d triangles\n", town.count / 3);
    sunlight.init(4096, 4096, true);
    local.init(2048, 2048, true);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Renderer::render(Camera cam, const Pose& pose, int w, int h, float shift, float blur, bool menu, bool paused) {
    float ar = float(w) / h;
    resolved.init(w, h);
    if (aa) scene.init(w, h, false, aa);
    mirror.init(max(2, w / 3), max(2, h / 3));
    actor.upload(true);
    people.upload(true);
    for (auto* part : VehiclePart::batches) part->prepare();
    V center = pose.p;
    // Time-of-day (issue #7): the shadow sun follows the clock; at night
    // the moon takes over so shadows stay readable instead of vanishing.
    V daySun = pose.sunDir;
    sun = daySun.y > -.08f ? daySun : unit(V(daySun.x, -.08f - daySun.y * .3f, daySun.z));
    skyline.prepare(pose.p);
    localVP = ortho(menu ? 6.f : 33.f) * view(center + sun * 155, center);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    if (len(center - shadeCenter) > 49.f) {
        shadeCenter = center.flat();
        sunVP = ortho(251) * view(shadeCenter + sun * 155, shadeCenter);
        sunlight.begin();
        use(shadow);
        uniform("vp", sunVP);
        town.draw();
        skyline.draw(center, center, {}, 2);
    }
    local.begin();
    use(shadow);
    uniform("vp", localVP);
    actor.draw();
    people.draw();
    VehiclePart::drawAll();
    Mat proj = perspective(cam.fov, ar, cam.eye.y > 62 ? 1.35f : .28f);
    proj.a[8] = -shift;
    for (int pass = 1; pass >= 0; pass--) {
        Camera active = pass ? reflectedCamera(cam, center) : cam;
        V eye = active.eye, aim = active.aim;
        V f = unit(aim - eye), up = Y + rightOf(f) * cam.bank, r = unit(cross(f, up)), u = cross(r, f);
        Mat vp = proj * view({}, aim - eye, up);
        if (pass) {
            reflectVP = proj * view(eye, aim, up);
            mirror.begin();
        } else
            (aa ? scene : resolved).begin();
        glDisable(GL_DEPTH_TEST);
        use(sky);
        bindTex("noiseTex", 0, noise);
        uniform("time", pose.time);
        uniform("shift", shift);
        uniform("sun", sun);
        uniform("skyZenith", pose.skyZenith);
        uniform("skyHorizon", pose.skyHorizon);
        uniform("nightAmt", pose.nightAmt);
        uniform("ahead", f);
        uniform("side", r * (ar * tanf(cam.fov * .5f * deg)));
        uniform("up", u * tanf(cam.fov * .5f * deg));
        triangle();
        glEnable(GL_DEPTH_TEST);
        use(world);
        uniform("vp", vp);
        glUniform2f(loc("depthMap"), -proj.a[10], proj.a[14]);
        uniform("eye", eye);
        uniform("sun", sun);
        uniform("sunTint", pose.sunTint);
        uniform("sunAmt", pose.sunAmt);
        uniform("ambientDay", pose.ambient);
        uniform("nightAmt", pose.nightAmt);
        uniform("fogTint", pose.fogTint);
        uniform("fogDensity", pose.fogDensity);
        uniform("time", pose.time);
        uniform("lightVP", sunVP);
        uniform("motionVP", localVP);
        uniform("reflectVP", reflectVP);
        // Nearest street lamps, as point lights (#17).
        float lampData[32] = {};
        int lampCount = 0;
        float lampDist[8];
        for (int i = 0; i < 8; i++) lampDist[i] = 1e9f;
        for (const auto& l : streetLights) {
            float d = len((l.p - pose.p).flat());
            for (int i = 0; i < 8; i++)
                if (d < lampDist[i]) {
                    for (int k = 7; k > i; k--) lampDist[k] = lampDist[k - 1];
                    for (int k = 7; k > i; k--)
                        for (int c = 0; c < 4; c++) lampData[k * 4 + c] = lampData[(k - 1) * 4 + c];
                    lampDist[i] = d;
                    lampData[i * 4 + 0] = l.p.x;
                    lampData[i * 4 + 1] = l.p.y;
                    lampData[i * 4 + 2] = l.p.z;
                    lampData[i * 4 + 3] = l.radius;
                    lampCount = min(8, lampCount + 1);
                    break;
                }
        }
        glUniform1i(loc("lampCount"), lampCount);
        if (lampCount) glUniform4fv(loc("lampPos"), lampCount, lampData);
        uniform("carPos", pose.p);
        uniform("carDir", forward(pose.yaw));
        uniform("carAmt", (pose.travel == DRIVER || pose.travel == MOTO) ? 1.f : 0.f);
        // Nearest lit traffic (#34): cars and motorcycles with a driver
        // at the wheel throw the same cone as the player's vehicle, so
        // their beams wash the road and anything in front of them.
        // Motorcycles get a shorter, dimmer beam from the front fork.
        {
            constexpr int kBeams = 12;
            float beamPos[48] = {};
            float beamDir[48] = {};
            float beamDist[kBeams];
            for (int i = 0; i < kBeams; i++) beamDist[i] = 1e9f;
            int beamCount = 0;
            for (const auto& e : pose.scene) {
                if (!e.lightsOn || e.kind < 0) continue;
                float d = len((e.p - pose.p).flat());
                if (d > 70.f) continue;
                bool moto = motorbike(e.kind);
                V f = forward(e.yaw);
                V origin = e.p + f * (moto ? .8f : 1.9f) + Y * (moto ? .95f : .68f);
                float range = moto ? 16.f : 28.f;
                float strength = moto ? .55f : 1.f;
                for (int i = 0; i < kBeams; i++) {
                    if (d >= beamDist[i]) continue;
                    for (int k = kBeams - 1; k > i; k--) {
                        beamDist[k] = beamDist[k - 1];
                        for (int c = 0; c < 4; c++) {
                            beamPos[k * 4 + c] = beamPos[(k - 1) * 4 + c];
                            beamDir[k * 4 + c] = beamDir[(k - 1) * 4 + c];
                        }
                    }
                    beamDist[i] = d;
                    beamPos[i * 4 + 0] = origin.x;
                    beamPos[i * 4 + 1] = origin.y;
                    beamPos[i * 4 + 2] = origin.z;
                    beamPos[i * 4 + 3] = strength;
                    beamDir[i * 4 + 0] = f.x;
                    beamDir[i * 4 + 1] = f.y;
                    beamDir[i * 4 + 2] = f.z;
                    beamDir[i * 4 + 3] = range;
                    beamCount = min(kBeams, beamCount + 1);
                    break;
                }
            }
            glUniform1i(loc("beamCount"), beamCount);
            if (beamCount) {
                glUniform4fv(loc("beamPos"), beamCount, beamPos);
                glUniform4fv(loc("beamDir"), beamCount, beamDir);
            }
        }
        bindTex("noiseTex", 0, noise);
        bindTex("lightTex", 1, sunlight.depth);
        bindTex("motionTex", 2, local.depth);
        bindTex("mirrorTex", 3, pass ? 0 : mirror.tex);
        glUniform1i(loc("reflecting"), pass);
        glEnable(GL_BLEND);
        town.draw();
        if (pose.underground) {
            if (subwayMeshDirty) {
                subwayMesh.upload();
                subwayMeshDirty = false;
            }
            subwayMesh.draw();
        }
        skyline.draw(center, eye, f, pass);
        if (!pass) water.draw();
        people.draw();
        VehiclePart::drawAll();
        actor.draw();
        glDisable(GL_BLEND);
    }
    VehiclePart::finish();
    if (aa) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, scene.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolved.fbo);
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    }
    if (aa)
        scene.begin();
    else
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    use(post);
    glUniform2f(loc("depthMap"), -proj.a[10], proj.a[14]);
    bindTex("scene", 0, resolved.tex);
    bindTex("depths", 1, resolved.depth);
    glUniform2f(loc("pixel"), 1.f / w, 1.f / h);
    uniform("focus", paused ? 100.f : len(cam.eye - cam.aim));
    uniform("blur", blur * h / 810.f);
    uniform("clock", floorf(pose.time * 17.f));
    triangle();
}

void Renderer::hud(float w, float h) {
    glEnable(GL_BLEND);
    use(ui);
    glUniform2f(loc("size"), w, h);
    overlay.upload(true);
    overlay.draw();
    glDisable(GL_BLEND);
    if (aa) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, scene.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, offscreen ? resolved.fbo : 0);
        glBlitFramebuffer(0, 0, scene.w, scene.h, 0, 0, scene.w, scene.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, offscreen ? resolved.fbo : 0);
    }
}

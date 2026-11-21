/* SwiftShader 4.1.0.7 on Mini loses primary color on untextured GLES1 draws.
 * A white RGB texel keeps the mesh's color and alpha in the textured path. */
static M3Gbool m3gBindSwiftShaderWhiteTexture(RenderContext *ctx,
                                             const Appearance *app,
                                             GLint *activeTexture)
{
    if (!ctx->swiftshaderColorChecked) {
        const char *renderer = (const char *) glGetString(GL_RENDERER);
        ctx->swiftshaderColorWorkaround =
            renderer && strstr(renderer, "SwiftShader 4.1.0.7");
        ctx->swiftshaderColorChecked = M3G_TRUE;
    }
    if (!ctx->swiftshaderColorWorkaround) {
        return M3G_FALSE;
    }
    for (int unit = 0; unit < M3G_NUM_TEXTURE_UNITS; ++unit) {
        if (app && app->texture[unit]) {
            return M3G_FALSE;
        }
    }

    glGetIntegerv(GL_ACTIVE_TEXTURE, activeTexture);
    glActiveTexture(GL_TEXTURE0);
    if (!ctx->swiftshaderWhiteTexture) {
        static const GLubyte white[] = {255, 255, 255, 255};

        /* The cached EGL contexts share texture objects. */
        glGenTextures(1, &ctx->swiftshaderWhiteTexture);
        if (!ctx->swiftshaderWhiteTexture) {
            glActiveTexture(*activeTexture);
            return M3G_FALSE;
        }
        glBindTexture(GL_TEXTURE_2D, ctx->swiftshaderWhiteTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0,
                     GL_RGB, GL_UNSIGNED_BYTE, white);
    } else {
        glBindTexture(GL_TEXTURE_2D, ctx->swiftshaderWhiteTexture);
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_TEXTURE_2D);
    return M3G_TRUE;
}

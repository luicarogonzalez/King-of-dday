/*
gl_post.c -- Vortex: live color adjustment of the 3D view, and the optic camo

r_saturation, r_brightness, r_contrast and r_gamma change the finished world
view without a vid_restart: the view is copied to a texture and drawn back
through a small GLSL program, before the screen blend and the HUD, so damage
flashes and the HUD keep their colors. Needs OpenGL 2.0 (the cvars do nothing
without it) and costs nothing while all four are 1.

Optic camo (RF_CAMO): the model is drawn with the view behind it, bent along
the model's normals like a lens, so a camouflaged player is a ripple in the
scene; RF_CAMO_FLICKER (the camo failing) bends it more and flashes patches of
the suit back. The view is copied once per frame, before the first
camo model (R_DrawCamoEntities). Without OpenGL 2.0 and two texture units the
camo models are only see-through.
*/

#include "gl_local.h"

// past the last image slot, so it never collides with a loaded texture
#define	TEXNUM_POSTFX	(TEXNUM_IMAGES + MAX_GLTEXTURES)
#define	TEXNUM_CAMOFX	(TEXNUM_POSTFX + 1)

// how far the camo bends the view behind it, in world units at the model's distance
#define	CAMO_STRENGTH			2.2f
#define	CAMO_WEAPON_STRENGTH	0.8f	// the own weapon, right in front of the eyes

cvar_t	*r_saturation;
cvar_t	*r_brightness;
cvar_t	*r_contrast;
cvar_t	*r_gamma;

static PFNGLCREATESHADERPROC		qglCreateShader;
static PFNGLSHADERSOURCEPROC		qglShaderSource;
static PFNGLCOMPILESHADERPROC		qglCompileShader;
static PFNGLGETSHADERIVPROC			qglGetShaderiv;
static PFNGLGETSHADERINFOLOGPROC	qglGetShaderInfoLog;
static PFNGLDELETESHADERPROC		qglDeleteShader;
static PFNGLCREATEPROGRAMPROC		qglCreateProgram;
static PFNGLATTACHSHADERPROC		qglAttachShader;
static PFNGLLINKPROGRAMPROC			qglLinkProgram;
static PFNGLGETPROGRAMIVPROC		qglGetProgramiv;
static PFNGLGETPROGRAMINFOLOGPROC	qglGetProgramInfoLog;
static PFNGLDELETEPROGRAMPROC		qglDeleteProgram;
static PFNGLUSEPROGRAMPROC			qglUseProgram;
static PFNGLGETUNIFORMLOCATIONPROC	qglGetUniformLocation;
static PFNGLUNIFORM1IPROC			qglUniform1i;
static PFNGLUNIFORM4FPROC			qglUniform4f;

static GLuint	post_program;		// 0 = no color adjustment on this driver
static GLint	post_grade;
static int		post_width, post_height;	// size of the copy texture, 0 until the first use

static GLuint	camo_program;		// 0 = camo models are only see-through
static GLint	camo_frame, camo_limit, camo_params;
static int		camo_width, camo_height;	// size of its copy texture, 0 until the first use
static GLint	camo_vp[4];			// viewport of the last copy

static const char *post_vertex =
	"void main (void)\n"
	"{\n"
	"	gl_Position = ftransform ();\n"
	"	gl_TexCoord[0] = gl_MultiTexCoord0;\n"
	"}\n";

// grade = saturation, contrast, brightness, 1 / gamma
static const char *post_fragment =
	"uniform sampler2D view;\n"
	"uniform vec4 grade;\n"
	"void main (void)\n"
	"{\n"
	"	vec3 c = texture2D (view, gl_TexCoord[0].st).rgb;\n"
	"	c = mix (vec3 (dot (c, vec3 (0.2126, 0.7152, 0.0722))), c, grade.x);\n"
	"	c = (c - 0.5) * grade.y + 0.5;\n"
	"	c = pow (clamp (c * grade.z, 0.0, 1.0), vec3 (grade.w));\n"
	"	gl_FragColor = vec4 (c, 1.0);\n"
	"}\n";

// the vertex normal comes in the vertex color, 0-1 (qgl has no glNormal)
static const char *camo_vertex =
	"varying vec3 normal;\n"
	"varying vec3 eye;\n"
	"varying vec3 local;\n"
	"void main (void)\n"
	"{\n"
	"	eye = (gl_ModelViewMatrix * gl_Vertex).xyz;\n"
	"	local = gl_Vertex.xyz;\n"
	"	normal = gl_NormalMatrix * (gl_Color.xyz * 2.0 - 1.0);\n"
	"	gl_TexCoord[0] = gl_MultiTexCoord0;\n"
	"	gl_Position = ftransform ();\n"
	"}\n";

// frame = viewport x, y, 1 / copy width, 1 / copy height
// limit = last s, t of the view in the copy, first s, t (texel centers)
// camo = time, focal length in pixels, failing (0 or 1), strength
static const char *camo_fragment =
	"uniform sampler2D skin;\n"
	"uniform sampler2D view;\n"
	"uniform vec4 frame;\n"
	"uniform vec4 limit;\n"
	"uniform vec4 camo;\n"
	"varying vec3 normal;\n"
	"varying vec3 eye;\n"
	"varying vec3 local;\n"
	"void main (void)\n"
	"{\n"
	"	vec3 n = normalize (normal);\n"
	"	float edge = 1.0 - abs (n.z);\n"
	"	vec3 suit = texture2D (skin, gl_TexCoord[0].st).rgb;\n"
	"	float lum = dot (suit, vec3 (0.299, 0.587, 0.114));\n"
	"	float t = camo.x;\n"
	// ripples crawl over the body
	"	vec2 ripple = vec2 (sin (local.z * 0.45 + local.x * 0.3 - t * 5.0),\n"
	"		cos (local.z * 0.37 + local.y * 0.3 + t * 3.7));\n"
	// like a lens: most along the silhouette, the skin's detail shows in it
	"	vec2 bend = n.xy * (0.6 + lum) + ripple * 0.25;\n"
	"	float pixels = camo.w * (1.0 + camo.z) * camo.y / max (-eye.z, 48.0);\n"
	"	vec2 st = clamp ((gl_FragCoord.xy - frame.xy + bend * pixels) * frame.zw, limit.zw, limit.xy);\n"
	"	vec3 c = texture2D (view, st).rgb;\n"
	// a faint rim where the light bends most
	"	c += vec3 (0.5, 0.7, 1.0) * pow (edge, 3.0) * (0.07 + 0.03 * ripple.x);\n"
	"	if (camo.z > 0.0)\n"
	"	{\n"
	// failing: a few patches of the suit itself flash back, dim, and a thin
	// electric edge; no tint over the whole body (it fails all through a fight)
	"		vec3 cell = floor (local * 0.12) + mod (floor (t * 12.0), 64.0);\n"
	"		float noise = fract (sin (dot (cell, vec3 (12.9898, 78.233, 37.719))) * 43758.5453);\n"
	"		c = mix (c, suit * 0.55, step (0.88, noise) * 0.4);\n"
	"		c += vec3 (0.3, 0.55, 1.0) * pow (edge, 4.0) * 0.06;\n"
	"	}\n"
	"	gl_FragColor = vec4 (c, 1.0);\n"
	"}\n";

static GLuint R_PostCompile (GLenum type, const char *source, const char *name)
{
	GLuint	shader;
	GLint	ok;
	char	log[1024];

	shader = qglCreateShader (type);
	qglShaderSource (shader, 1, &source, NULL);
	qglCompileShader (shader);
	qglGetShaderiv (shader, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		log[0] = 0;
		qglGetShaderInfoLog (shader, sizeof(log), NULL, log);
		ri.Con_Printf (PRINT_ALL, "...%s shader failed: %s\n", name, log);
		qglDeleteShader (shader);
		return 0;
	}

	return shader;
}

static GLuint R_PostLink (const char *vertex, const char *fragment, const char *name)
{
	GLuint	vs, fs, program;
	GLint	ok;
	char	log[1024];

	vs = R_PostCompile (GL_VERTEX_SHADER, vertex, name);
	fs = R_PostCompile (GL_FRAGMENT_SHADER, fragment, name);
	if (!vs || !fs)
	{
		if (vs)
			qglDeleteShader (vs);
		if (fs)
			qglDeleteShader (fs);
		return 0;
	}

	program = qglCreateProgram ();
	qglAttachShader (program, vs);
	qglAttachShader (program, fs);
	qglLinkProgram (program);

	// the program keeps them while they're attached
	qglDeleteShader (vs);
	qglDeleteShader (fs);

	qglGetProgramiv (program, GL_LINK_STATUS, &ok);
	if (!ok)
	{
		log[0] = 0;
		qglGetProgramInfoLog (program, sizeof(log), NULL, log);
		ri.Con_Printf (PRINT_ALL, "...%s program failed: %s\n", name, log);
		qglDeleteProgram (program);
		return 0;
	}

	return program;
}

void R_PostInit (void)
{
	r_saturation = ri.Cvar_Get ("r_saturation", "1", CVAR_ARCHIVE);
	r_brightness = ri.Cvar_Get ("r_brightness", "1", CVAR_ARCHIVE);
	r_contrast = ri.Cvar_Get ("r_contrast", "1", CVAR_ARCHIVE);
	r_gamma = ri.Cvar_Get ("r_gamma", "1", CVAR_ARCHIVE);

	post_program = 0;
	post_width = post_height = 0;
	camo_program = 0;
	camo_width = camo_height = 0;

	if (atoi (gl_config.version_string) < 2)
	{
		ri.Con_Printf (PRINT_ALL, "...OpenGL 2.0 not found, no color adjustment or optic camo\n");
		return;
	}

	qglCreateShader = (PFNGLCREATESHADERPROC)qwglGetProcAddress ("glCreateShader");
	qglShaderSource = (PFNGLSHADERSOURCEPROC)qwglGetProcAddress ("glShaderSource");
	qglCompileShader = (PFNGLCOMPILESHADERPROC)qwglGetProcAddress ("glCompileShader");
	qglGetShaderiv = (PFNGLGETSHADERIVPROC)qwglGetProcAddress ("glGetShaderiv");
	qglGetShaderInfoLog = (PFNGLGETSHADERINFOLOGPROC)qwglGetProcAddress ("glGetShaderInfoLog");
	qglDeleteShader = (PFNGLDELETESHADERPROC)qwglGetProcAddress ("glDeleteShader");
	qglCreateProgram = (PFNGLCREATEPROGRAMPROC)qwglGetProcAddress ("glCreateProgram");
	qglAttachShader = (PFNGLATTACHSHADERPROC)qwglGetProcAddress ("glAttachShader");
	qglLinkProgram = (PFNGLLINKPROGRAMPROC)qwglGetProcAddress ("glLinkProgram");
	qglGetProgramiv = (PFNGLGETPROGRAMIVPROC)qwglGetProcAddress ("glGetProgramiv");
	qglGetProgramInfoLog = (PFNGLGETPROGRAMINFOLOGPROC)qwglGetProcAddress ("glGetProgramInfoLog");
	qglDeleteProgram = (PFNGLDELETEPROGRAMPROC)qwglGetProcAddress ("glDeleteProgram");
	qglUseProgram = (PFNGLUSEPROGRAMPROC)qwglGetProcAddress ("glUseProgram");
	qglGetUniformLocation = (PFNGLGETUNIFORMLOCATIONPROC)qwglGetProcAddress ("glGetUniformLocation");
	qglUniform1i = (PFNGLUNIFORM1IPROC)qwglGetProcAddress ("glUniform1i");
	qglUniform4f = (PFNGLUNIFORM4FPROC)qwglGetProcAddress ("glUniform4f");

	if (!qglCreateShader || !qglShaderSource || !qglCompileShader || !qglGetShaderiv ||
		!qglGetShaderInfoLog || !qglDeleteShader || !qglCreateProgram || !qglAttachShader ||
		!qglLinkProgram || !qglGetProgramiv || !qglGetProgramInfoLog || !qglDeleteProgram ||
		!qglUseProgram || !qglGetUniformLocation || !qglUniform1i || !qglUniform4f)
	{
		ri.Con_Printf (PRINT_ALL, "...GLSL functions not found, no color adjustment or optic camo\n");
		return;
	}

	post_program = R_PostLink (post_vertex, post_fragment, "color adjustment");
	if (post_program)
	{
		qglUseProgram (post_program);
		qglUniform1i (qglGetUniformLocation (post_program, "view"), 0);
		post_grade = qglGetUniformLocation (post_program, "grade");
		qglUseProgram (0);

		ri.Con_Printf (PRINT_ALL, "...using GLSL color adjustment\n");
	}

	// the skin goes on the first texture unit, the view behind on the second
	if (!qglActiveTextureARB && !qglSelectTextureSGIS)
	{
		ri.Con_Printf (PRINT_ALL, "...no multitexture, no optic camo\n");
		return;
	}

	camo_program = R_PostLink (camo_vertex, camo_fragment, "optic camo");
	if (camo_program)
	{
		qglUseProgram (camo_program);
		qglUniform1i (qglGetUniformLocation (camo_program, "skin"), 0);
		qglUniform1i (qglGetUniformLocation (camo_program, "view"), 1);
		camo_frame = qglGetUniformLocation (camo_program, "frame");
		camo_limit = qglGetUniformLocation (camo_program, "limit");
		camo_params = qglGetUniformLocation (camo_program, "camo");
		qglUseProgram (0);

		ri.Con_Printf (PRINT_ALL, "...using GLSL optic camo\n");
	}
}

void R_PostShutdown (void)
{
	GLuint	texnum;

	if (post_program)
		qglDeleteProgram (post_program);
	if (post_width)
	{
		texnum = TEXNUM_POSTFX;
		qglDeleteTextures (1, &texnum);
	}

	if (camo_program)
		qglDeleteProgram (camo_program);
	if (camo_width)
	{
		texnum = TEXNUM_CAMOFX;
		qglDeleteTextures (1, &texnum);
	}

	post_program = 0;
	post_width = post_height = 0;
	camo_program = 0;
	camo_width = camo_height = 0;
}

static float R_PostClamp (float value, float min, float max)
{
	if (value < min)
		return min;
	if (value > max)
		return max;
	return value;
}

// called by R_RenderView right after the world, with its viewport still set
void R_PostDraw (void)
{
	float	saturation, contrast, brightness, gamma;
	GLint	vp[4];
	float	s, t;

	if (!post_program || (r_newrefdef.rdflags & RDF_NOWORLDMODEL))
		return;

	saturation = R_PostClamp (r_saturation->value, 0, 2);
	contrast = R_PostClamp (r_contrast->value, 0.25f, 2);
	brightness = R_PostClamp (r_brightness->value, 0.25f, 2);
	gamma = R_PostClamp (r_gamma->value, 0.25f, 3);

	if (saturation == 1 && contrast == 1 && brightness == 1 && gamma == 1)
		return;

	qglGetIntegerv (GL_VIEWPORT, vp);
	if (vp[2] <= 0 || vp[3] <= 0)
		return;

	GL_MBind (GL_TEXTURE0, TEXNUM_POSTFX);

	if (vp[2] > post_width || vp[3] > post_height)
	{
		if (vp[2] > post_width)
			post_width = vp[2];
		if (vp[3] > post_height)
			post_height = vp[3];

		qglTexImage2D (GL_TEXTURE_2D, 0, GL_RGB8, post_width, post_height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
		qglTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		qglTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		qglTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
		qglTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
	}

	qglCopyTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, vp[0], vp[1], vp[2], vp[3]);

	qglPushAttrib (GL_ENABLE_BIT);
	qglDisable (GL_DEPTH_TEST);
	qglDisable (GL_BLEND);
	qglDisable (GL_ALPHA_TEST);
	qglDisable (GL_CULL_FACE);

	qglMatrixMode (GL_PROJECTION);
	qglPushMatrix ();
	qglLoadIdentity ();
	qglOrtho (0, 1, 0, 1, -1, 1);
	qglMatrixMode (GL_MODELVIEW);
	qglPushMatrix ();
	qglLoadIdentity ();

	qglUseProgram (post_program);
	qglUniform4f (post_grade, saturation, contrast, brightness, 1.0f / gamma);

	s = (float)vp[2] / post_width;
	t = (float)vp[3] / post_height;

	qglBegin (GL_QUADS);
	qglTexCoord2f (0, 0);
	qglVertex2f (0, 0);
	qglTexCoord2f (s, 0);
	qglVertex2f (1, 0);
	qglTexCoord2f (s, t);
	qglVertex2f (1, 1);
	qglTexCoord2f (0, t);
	qglVertex2f (0, 1);
	qglEnd ();

	qglUseProgram (0);

	qglMatrixMode (GL_PROJECTION);
	qglPopMatrix ();
	qglMatrixMode (GL_MODELVIEW);
	qglPopMatrix ();

	qglPopAttrib ();
}

// true when the camo models of this view are drawn through the camo program
qboolean R_CamoReady (void)
{
	return camo_program && !(r_newrefdef.rdflags & RDF_NOWORLDMODEL);
}

// the view so far, for the camo models to bend; false if there's no viewport
qboolean R_CamoCopyView (void)
{
	qglGetIntegerv (GL_VIEWPORT, camo_vp);
	if (camo_vp[2] <= 0 || camo_vp[3] <= 0)
		return false;

	GL_MBind (GL_TEXTURE1, TEXNUM_CAMOFX);

	if (camo_vp[2] > camo_width || camo_vp[3] > camo_height)
	{
		if (camo_vp[2] > camo_width)
			camo_width = camo_vp[2];
		if (camo_vp[3] > camo_height)
			camo_height = camo_vp[3];

		// linear, so the bend doesn't step pixel by pixel
		qglTexImage2D (GL_TEXTURE_2D, 0, GL_RGB8, camo_width, camo_height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
		qglTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		qglTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		qglTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
		qglTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
	}

	qglCopyTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, camo_vp[0], camo_vp[1], camo_vp[2], camo_vp[3]);

	GL_SelectTexture (GL_TEXTURE0);
	return true;
}

// the camo program for currententity, its skin already bound to the first unit
void R_CamoBind (void)
{
	float	focal, strength;

	GL_MBind (GL_TEXTURE1, TEXNUM_CAMOFX);
	GL_SelectTexture (GL_TEXTURE0);

	focal = camo_vp[3] * 0.5f / (float)tan (r_newrefdef.fov_y * M_PI / 360);
	strength = (currententity->flags & RF_WEAPONMODEL) ? CAMO_WEAPON_STRENGTH : CAMO_STRENGTH;

	qglUseProgram (camo_program);
	qglUniform4f (camo_frame, (float)camo_vp[0], (float)camo_vp[1], 1.0f / camo_width, 1.0f / camo_height);
	qglUniform4f (camo_limit, (camo_vp[2] - 0.5f) / camo_width, (camo_vp[3] - 0.5f) / camo_height,
		0.5f / camo_width, 0.5f / camo_height);
	qglUniform4f (camo_params, r_newrefdef.time, focal,
		(currententity->flags & RF_CAMO_FLICKER) ? 1.0f : 0.0f, strength);
}

void R_CamoUnbind (void)
{
	qglUseProgram (0);
}

#include "EnvMapShader.h"
#include <string.h>

static const char *envVert = R"(
uniform vec4 u_envU;
uniform vec4 u_envV;
uniform vec4 u_envW;
uniform float u_envFromTex1;
VSIN(ATTRIB_POS) vec3 in_pos;
VSOUT vec4 v_color;
VSOUT vec2 v_tex0;
VSOUT vec3 v_env;
VSOUT float v_fog;
void main(void)
{
	vec4 Vertex = u_world * vec4(in_pos, 1.0);
	gl_Position = u_proj * u_view * Vertex;
	vec3 Normal = mat3(u_world) * in_normal;
	v_tex0 = in_tex0;
	vec4 envIn;
	if (u_envFromTex1 > 0.5)
		envIn = vec4(in_tex1, 1.0, 1.0);
	else
		envIn = vec4((u_view * vec4(Normal, 0.0)).xyz * vec3(1.0, 1.0, -1.0), 1.0);
	v_env = vec3(dot(envIn, u_envU), dot(envIn, u_envV), dot(envIn, u_envW));
	v_color = in_color;
	v_color.rgb += u_ambLight.rgb*surfAmbient;
	v_color.rgb += DoDynamicLight(Vertex.xyz, Normal)*surfDiffuse;
	v_color = clamp(v_color, 0.0, 1.0);
	v_color *= u_matColor;
	v_fog = DoFog(gl_Position.w);
}
)";

static const char *envFrag = R"(
uniform sampler2D tex0;
uniform sampler2D tex1;
uniform vec4 u_envCombine;
FSIN vec4 v_color;
FSIN vec2 v_tex0;
FSIN vec3 v_env;
FSIN float v_fog;
void main(void)
{
	vec4 color = v_color*texture(tex0, vec2(v_tex0.x, 1.0-v_tex0.y));
	vec2 envUv = v_env.xy/v_env.z;
	vec4 pcEnv = texture(tex1, vec2(envUv.x, 1.0-envUv.y));
	color.rgb = clamp(mix(color.rgb, pcEnv.rgb, u_envCombine.z) + pcEnv.rgb*(u_envCombine.x + u_envCombine.y*v_color.rgb), 0.0, 1.0);
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	DoAlphaTest(color.a);
	FRAGCOLOR(color);
}
)";

struct EnvShaderVariant
{
	rw::gl3::Shader *shader;
	GLint locU;
	GLint locV;
	GLint locW;
	GLint locCombine;
	GLint locFromTex1;
};

static EnvShaderVariant envShaders[2][2];
static bool envShadersCreated;
static EnvShaderVariant *currentEnvShader;

static void createEnvShaderVariant(EnvShaderVariant *variant, bool fullLight, bool alphaTest)
{
	const char *vs[] = { rw::gl3::shaderDecl,
	                     fullLight ? "#define DIRECTIONALS\n#define POINTLIGHTS\n#define SPOTLIGHTS\n" : "",
	                     rw::gl3::header_vert_src, envVert, nil };
	const char *fs[] = { rw::gl3::shaderDecl, alphaTest ? "" : "#define NO_ALPHATEST\n",
	                     rw::gl3::header_frag_src, envFrag, nil };

	variant->shader = rw::gl3::Shader::create(vs, fs);
	variant->locU = -1;
	variant->locV = -1;
	variant->locW = -1;
	variant->locCombine = -1;
	variant->locFromTex1 = -1;
	if (variant->shader)
	{
		variant->locU = glGetUniformLocation(variant->shader->program, "u_envU");
		variant->locV = glGetUniformLocation(variant->shader->program, "u_envV");
		variant->locW = glGetUniformLocation(variant->shader->program, "u_envW");
		variant->locCombine = glGetUniformLocation(variant->shader->program, "u_envCombine");
		variant->locFromTex1 = glGetUniformLocation(variant->shader->program, "u_envFromTex1");
	}
}

bool PipeEnvUseShader(bool fullLight, bool alphaTest)
{
	if (!envShadersCreated)
	{
		for (int i = 0; i < 2; i++)
			for (int j = 0; j < 2; j++)
				createEnvShaderVariant(&envShaders[i][j], i != 0, j != 0);
		envShadersCreated = true;
	}

	EnvShaderVariant *variant = &envShaders[fullLight ? 1 : 0][alphaTest ? 1 : 0];
	if (!variant->shader)
		return false;

	variant->shader->use();
	currentEnvShader = variant;
	return true;
}

void PipeEnvSetEnvMap(RwTexture *texture, bool fromTexCoords1, const float *u, const float *v, const float *w,
                      float coefficient, float diffuseWeight, float blend)
{
	rw::gl3::setTexture(1, texture);
	if (!currentEnvShader)
		return;

	glUniform4f(currentEnvShader->locU, u[0], u[1], u[2], u[3]);
	glUniform4f(currentEnvShader->locV, v[0], v[1], v[2], v[3]);
	glUniform4f(currentEnvShader->locW, w[0], w[1], w[2], w[3]);
	glUniform4f(currentEnvShader->locCombine, coefficient, diffuseWeight, blend, 0.0f);
	glUniform1f(currentEnvShader->locFromTex1, fromTexCoords1 ? 1.0f : 0.0f);
}

#include "rendering/Shader.hpp"

std::shared_ptr<QOpenGLShaderProgram> CreateLambertShader()
{
    auto prog = std::make_shared<QOpenGLShaderProgram>();

    const char* vs = R"(
        #version 330 core
        layout(location=0) in vec3 aPosition;
        layout(location=1) in vec3 aNormal;
        layout(location=2) in vec2 aTexcoord;
        uniform mat4 uModel;
        uniform mat4 uView;
        uniform mat4 uProj;
        out vec3 vNormal;
        out vec2 vUv;
        void main(){
            vNormal = mat3(uModel) * aNormal;
            vUv = aTexcoord;
            gl_Position = uProj * uView * uModel * vec4(aPosition, 1.0);
        }
    )";

    const char* fs = R"(
        #version 330 core
        in vec3 vNormal;
        in vec2 vUv;
        out vec4 FragColor;
        uniform sampler2D uTex;
        void main(){
            vec3 L = normalize(vec3(0.3, 0.8, 0.6));
            float ndl = max(dot(normalize(vNormal), L), 0.15);
            vec4 albedo = texture(uTex, vUv);
            FragColor = vec4(albedo.rgb * ndl, albedo.a);
        }
    )";

    prog->addShaderFromSourceCode(QOpenGLShader::Vertex, vs);
    prog->addShaderFromSourceCode(QOpenGLShader::Fragment, fs);
    prog->link();
    return prog;
}

#ifndef SHADER_HPP
#define SHADER_HPP

#include <memory>
#include <QOpenGLShaderProgram>

std::shared_ptr<QOpenGLShaderProgram> CreateLambertShader();

#endif

#include "Shader.h"
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
	bool ReadSource(const char* stage, const char* path, std::string& source)
	{
		try
		{
			source = Utils::GetFileContents(path);
			return true;
		}
		catch (const std::runtime_error& error)
		{
			std::cerr << "[ERROR] [Shader] " << stage << " source load failed\n  "
				<< error.what() << '\n';
			return false;
		}
	}

	template<typename Query, typename ReadLog>
	std::string DriverLog(GLuint object, Query query, ReadLog readLog)
	{
		GLint capacity = 0;
		query(object, GL_INFO_LOG_LENGTH, &capacity);
		if (capacity > 1)
		{
			// GL_INFO_LOG_LENGTH includes the terminator. The returned count excludes it.
			std::string log(static_cast<std::size_t>(capacity), '\0');
			GLsizei written = 0;
			readLog(object, capacity, &written, log.data());
			if (written > 0)
			{
				log.resize(static_cast<std::size_t>(written));
				if (log.back() != '\n') log += '\n';
				return log;
			}
		}
		return "No diagnostic provided by the OpenGL driver.\n";
	}

	bool Compiled(GLuint shader, const char* stage, const char* path)
	{
		GLint status = GL_FALSE;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
		if (status == GL_TRUE) return true;

		std::cerr << "[ERROR] [Shader] " << stage << " compilation failed\n"
			<< "  File: " << path << '\n'
			<< DriverLog(shader, glGetShaderiv, glGetShaderInfoLog);
		return false;
	}

	bool Linked(GLuint program, const char* vertexPath, const char* fragmentPath)
	{
		GLint status = GL_FALSE;
		glGetProgramiv(program, GL_LINK_STATUS, &status);
		if (status == GL_TRUE) return true;

		std::cerr << "[ERROR] [Shader] Program linking failed\n"
			<< "  Vertex: " << vertexPath << '\n'
			<< "  Fragment: " << fragmentPath << '\n'
			<< DriverLog(program, glGetProgramiv, glGetProgramInfoLog);
		return false;
	}
}

bool Shader::Create(const char* vertexShaderPath, const char* fragmentShaderPath)
{
	std::string vertexCode, fragmentCode;
	if (!ReadSource("Vertex", vertexShaderPath, vertexCode) ||
		!ReadSource("Fragment", fragmentShaderPath, fragmentCode))
		return false;

	const char* vertexSource = vertexCode.c_str(); // Convert the VS code into a recognizable format by GLAD (zero-terminated array of characters)
	const char* fragmentSource = fragmentCode.c_str(); // Convert the FS code into a recognizable format by GLAD (zero-terminated array of characters)

	GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER); // Create VS object
	glShaderSource(vertexShader, 1, &vertexSource, NULL); // Attach VS source code to VS object
	glCompileShader(vertexShader); // Compile VS into machine code
	// Check for errors for VS
	if (!Compiled(vertexShader, "Vertex", vertexShaderPath))
	{
		glDeleteShader(vertexShader);
		return false;
	}

	GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER); // Create FS object
	glShaderSource(fragmentShader, 1, &fragmentSource, NULL); // Attach FS source code to VS object
	glCompileShader(fragmentShader); // Compile FS into machine code
	// Check for errors for FS
	if (!Compiled(fragmentShader, "Fragment", fragmentShaderPath))
	{
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);
		return false;
	}

	const GLuint program = glCreateProgram();
	glAttachShader(program, vertexShader);
	glAttachShader(program, fragmentShader);
	glLinkProgram(program);
	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);
	if (!Linked(program, vertexShaderPath, fragmentShaderPath))
	{
		glDeleteProgram(program);
		return false;
	}
	Delete();
	id = program;
	return true;
}

void Shader::Delete()
{
	if (id != 0)
		glDeleteProgram(id);
	id = 0;
}

void Shader::Use()
{
	glUseProgram(id); // Use shader
}

void Shader::InitMatrices(glm::mat4 view, glm::mat4 projection)
{
	Utils::SendMatrix4x4_Uniform(id, "view", view); // Send view matrix as uniform to the GPU
	Utils::SendMatrix4x4_Uniform(id, "projection", projection); // Send projection matrix as uniform to the GPU
}

void Shader::InitMaterial(glm::vec3 lightSrcPosition, glm::vec3 lightSrcColor, glm::vec3 cameraPosition,
	glm::vec3 ambient, glm::vec3 diffuse, glm::vec3 specular, float shininess)
{
	Utils::Send3f_Uniform(id, "material.ambient", ambient); // Send material ambient color to the GPU
	Utils::Send3f_Uniform(id, "material.diffuse", diffuse); // Send material diffuse color to the GPU
	Utils::Send3f_Uniform(id, "material.specular", specular); // Send material specular color to the GPU
	Utils::Send1f_Uniform(id, "material.shininess", shininess); // Send material shininess value to the GPU
	Utils::Send3f_Uniform(id, "lightPos", lightSrcPosition); // Send light position as uniform to the GPU
	Utils::Send3f_Uniform(id, "lightColor", lightSrcColor); // Send light color as uniform to the GPU
	Utils::Send3f_Uniform(id, "camPos", cameraPosition); // Send camera position as uniform to the GPU
}

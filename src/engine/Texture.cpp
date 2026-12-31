#include "Texture.h"

bool Texture::Create(const char* imagePath, GLuint id, GLenum unit)
{
	bytes.reset();
	if (!imagePath) return false;
	stbi_set_flip_vertically_on_load(true);
	int channels = 0;
	auto* image = stbi_load(imagePath, &widthImage, &heightImage, &channels, 0);
	if (!image) return false;
	bytes.reset(image, stbi_image_free);

	GLint limit = 0;
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
	if (widthImage <= 0 || heightImage <= 0 || widthImage > limit || heightImage > limit ||
		channels < 1 || channels > 4)
	{
		bytes.reset();
		return false;
	}
	const GLenum formats[] = {GL_RED, GL_RG, GL_RGB, GL_RGBA};
	format = formats[channels - 1];
	glGenTextures(1, &id);
	glActiveTexture(unit);
	return true;
}

void Texture::Delete(GLuint id)
{
	glDeleteTextures(1, &id); // Delete texture by id
}

void Texture::Bind(GLenum dimension, GLuint id)
{
	this->dimension = dimension;
	glBindTexture(dimension, id); // Bind the texture as 2D texture
}

void Texture::Unbind()
{
	glBindTexture(dimension, 0); // Unbind texture
}

int Texture::GenerateMipmap(GLint interpType, GLint wrapType)
{
	// The caller can retry with a border color without decoding the image again.
	if (wrapType == GL_CLAMP_TO_BORDER) return -1;
	return Upload(interpType, wrapType, nullptr);
}

int Texture::GenerateMipmap(GLint interpType, const float (&borderColor)[4])
{
	return Upload(interpType, GL_CLAMP_TO_BORDER, borderColor);
}

int Texture::Upload(GLint interpType, GLint wrapType, const float* borderColor)
{
	if (!bytes) return -1;
	glTexParameteri(dimension, GL_TEXTURE_MIN_FILTER, interpType);
	glTexParameteri(dimension, GL_TEXTURE_MAG_FILTER, interpType);
	glTexParameteri(dimension, GL_TEXTURE_WRAP_S, wrapType);
	glTexParameteri(dimension, GL_TEXTURE_WRAP_T, wrapType);
	if (borderColor) glTexParameterfv(dimension, GL_TEXTURE_BORDER_COLOR, borderColor);

	// stb stores gray + alpha in two channels. Restore the normal mapping on reuse.
	const GLint grayAlpha[] = {GL_RED, GL_RED, GL_RED, GL_GREEN};
	const GLint rgba[] = {GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA};
	glTexParameteriv(dimension, GL_TEXTURE_SWIZZLE_RGBA, format == GL_RG ? grayAlpha : rgba);

	GLint alignment;
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(dimension, 0, format, widthImage, heightImage, 0, format, GL_UNSIGNED_BYTE, bytes.get());
	glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
	bytes.reset();
	glGenerateMipmap(dimension);
	return 0;
}
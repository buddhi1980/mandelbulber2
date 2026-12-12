/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2014-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
 *                                        ,=mm=§M ]=4 yJKA"/-Nsaj  "Bw,==,,
 * This file is part of Mandelbulber.    §R.r= jw",M  Km .mM  FW ",§=ß., ,TN
 *                                     ,4R =%["w[N=7]J '"5=],""]]M,w,-; T=]M
 * Mandelbulber is free software:     §R.ß~-Q/M=,=5"v"]=Qf,'§"M= =,M.§ Rz]M"Kw
 * you can redistribute it and/or     §w "xDY.J ' -"m=====WeC=\ ""%""y=%"]"" §
 * modify it under the terms of the    "§M=M =D=4"N #"%==A%p M§ M6  R' #"=~.4M
 * GNU General Public License as        §W =, ][T"]C  §  § '§ e===~ U  !§[Z ]N
 * published by the                    4M",,Jm=,"=e~  §  §  j]]""N  BmM"py=ßM
 * Free Software Foundation,          ]§ T,M=& 'YmMMpM9MMM%=w=,,=MT]M m§;'§,
 * either version 3 of the License,    TWw [.j"5=~N[=§%=%W,T ]R,"=="Y[LFT ]N
 * or (at your option)                   TW=,-#"%=;[  =Q:["V""  ],,M.m == ]N
 * any later version.                      J§"mr"] ,=,," =="""J]= M"M"]==ß"
 *                                          §= "=C=4 §"eM "=B:m|4"]#F,§~
 * Mandelbulber is distributed in            "9w=,,]w em%wJ '"~" ,=,,ß"
 * the hope that it will be useful,                 . "K=  ,=RMMMßM"""
 * but WITHOUT ANY WARRANTY;                            .'''
 * without even the implied warranty
 * of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 * You should have received a copy of the GNU General Public License
 * along with Mandelbulber. If not, see <http://www.gnu.org/licenses/>.
 *
 * ###########################################################################
 *
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * file operation functions
 */

#include "files.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include "cimage.hpp"
#include "crt_portable.hpp"
#include "error_message.hpp"
#include "initparameters.hpp"
#include "png_calls.h"
#include "system_data.hpp"
#include "system_directories.hpp"
#include "write_log.hpp"

// custom includes
extern "C"
{
#include <png.h>
}

using namespace std;

string logfileName;

//***************************** Index filename *************************
// function for numerating file names
// in:	filename - file name without extension
//		extension
//		number - number to apply
// out:	fullname - file name with added number
std::string IndexFilename(const char *filename, const char *extension, int number)
{
	char tmp[16];
	snprintf(tmp, sizeof(tmp), "%.5i", number);
	return std::string(filename) + tmp + "." + extension;
}

bool FileIfExists(const char *filename)
{
	FILE *file;
	file = OpenFile(filename, "r");
	if (file)
	{
		fclose(file);
		return true;
	}
	else
		return false;
}

int fcopy(const char *source, const char *dest)
{
	// ------ file reading

	FILE *pFile;
	long int lSize;
	std::vector<char> buffer;
	size_t result;

	pFile = OpenFile(source, "rb");
	if (pFile == nullptr)
	{
		qCritical() << "Can't open source file for copying: " << source;
		return 1;
	}

	// obtain file size:
	fseek(pFile, 0, SEEK_END);
	lSize = ftell(pFile);
	rewind(pFile);

	if (lSize > 0)
	{
		// allocate memory to contain the whole file:
		buffer.resize(lSize);

		// copy the file into the buffer:
		result = fread(buffer.data(), 1, lSize, pFile);
		if (result != size_t(lSize))
		{
			qCritical() << "Can't read source file for copying: " << source;
			fclose(pFile);
			return 2;
		}
	}
	else
	{
		qCritical() << "Can't obtain file size: " << source;
		fclose(pFile);
		return 4;
	}
	fclose(pFile);

	// ----- file writing

	pFile = OpenFile(dest, "wb");
	if (pFile == nullptr)
	{
		qCritical() << "Can't open destination file for copying: " << dest;
		return 3;
	}
	fwrite(buffer.data(), 1, lSize, pFile);
	fclose(pFile);

	return 0;
}

int fcopy(const QString &source, const QString &dest)
{
	// ------ file reading

	std::vector<char> buffer;

	FILE *pFile = OpenFile(source.toLocal8Bit().constData(), "rb");
	if (pFile == nullptr)
	{
		qCritical() << "Can't open source file for copying: " << source;
		WriteLogString("Can't open source file for copying", source, 1);
		return 1;
	}

	// obtain file size:
	fseek(pFile, 0, SEEK_END);
	const long int lSize = ftell(pFile);
	rewind(pFile);

	// allocate memory to contain the whole file:
	if (lSize > 0)
	{
		buffer.resize(lSize);

		// copy the file into the buffer:
		const size_t result = fread(buffer.data(), 1, lSize, pFile);
		if (result != size_t(lSize))
		{
			qCritical() << "Can't read source file for copying: " << source;
			WriteLogString("Can't read source file for copying", source, 1);
			fclose(pFile);
			return 2;
		}
	}
	else
	{
		qCritical() << "Can't obtain file size: " << source;
		fclose(pFile);
		return 4;
	}
	fclose(pFile);

	// ----- file writing

	pFile = OpenFile(dest.toLocal8Bit().constData(), "wb");
	if (pFile == nullptr)
	{
		qCritical() << "Can't open destination file for copying: " << dest;
		WriteLogString("Can't open destination file for copying", dest, 1);
		return 3;
	}
	fwrite(buffer.data(), 1, lSize, pFile);
	fclose(pFile);

	WriteLogString("File copied", dest, 2);
	return 0;
}

string removeFileExtension(const string &filename)
{
	size_t lastdot = filename.find_last_of(".");
	size_t lastSlash = filename.find_last_of("/");
	size_t lastBackSlash = filename.find_last_of("\\");
	if (lastdot == string::npos)
	{
		return filename;
	}
	else
	{
		if ((lastdot > lastSlash || lastSlash == string::npos)
				&& (lastdot > lastBackSlash || lastBackSlash == string::npos))
		{
			return filename.substr(0, lastdot);
		}
		else
		{
			return filename;
		}
	}
}

void BufferNormalize16(sRGB16 *buffer, unsigned int size)
{
	int maxR = 0;
	int maxG = 0;
	int maxB = 0;
	for (unsigned int i = 0; i < size; i++)
	{
		int R = buffer[i].R;
		if (R > maxR) maxR = R;
		int G = buffer[i].G;
		if (G > maxG) maxG = G;
		int B = buffer[i].B;
		if (B > maxB) maxB = B;
	}
	int max;
	max = (maxR > maxG) ? maxR : maxG;
	max = (maxB > max) ? maxB : max;
	double factor = 1.0;
	if (max > 0) factor = 65535.0 / max;
	for (unsigned int i = 0; i < size; i++)
	{
		buffer[i].R *= factor;
		buffer[i].G *= factor;
		buffer[i].B *= factor;
	}
}

static QStringList SaveImageChannels(QString filename, ImageFileSave::enumImageFileType fileType,
	std::shared_ptr<cImage> image, QObject *updateReceiver, const QString &withoutDofPostfix)
{
	QStringList listOfSavedFiles;

	ImageFileSave::ImageConfig imageConfig;
	QStringList imageChannelNames = ImageFileSave::ImageChannelNames();

	// read image config from preferences
	for (int i = 0; i < imageChannelNames.size(); i++)
	{
		QString imageChannelName = imageChannelNames.at(i);
		if (gPar->Get<bool>(imageChannelName + "_enabled"))
		{
			ImageFileSave::enumImageContentType contentType = ImageFileSave::enumImageContentType(i);
			// the DOF effect changes only the color and alpha channels
			if (!withoutDofPostfix.isEmpty() && contentType != ImageFileSave::IMAGE_CONTENT_COLOR
					&& contentType != ImageFileSave::IMAGE_CONTENT_ALPHA)
				continue;
			ImageFileSave::enumImageChannelQualityType channelQuality =
				ImageFileSave::enumImageChannelQualityType(gPar->Get<int>(imageChannelName + "_quality"));
			QString postfix = gPar->Get<QString>(imageChannelName + "_postfix");
			imageConfig.insert(
				contentType, ImageFileSave::structSaveImageChannel(contentType, channelQuality, postfix));
		}
	}

	if (image->IsStereoLeftRight() && gPar->Get<bool>("stereoscopic_in_separate_files"))
	{
		std::shared_ptr<cImage> leftImage(new cImage(1, 1, true));
		std::shared_ptr<cImage> rightImage(new cImage(1, 1, true));
		image->GetStereoLeftRightImages(leftImage, rightImage);

		// save left
		{
			QString fileWithoutExtension =
				ImageFileSave::ImageNameWithoutExtension(filename) + withoutDofPostfix + "_left";
			std::shared_ptr<ImageFileSave> imageFileSave =
				ImageFileSave::create(fileWithoutExtension, fileType, leftImage, imageConfig);
			if (updateReceiver != nullptr)
			{
				QObject::connect(imageFileSave.get(),
					SIGNAL(updateProgressAndStatus(const QString &, const QString &, double)), updateReceiver,
					SLOT(slotUpdateProgressAndStatus(const QString &, const QString &, double)));
			}
			QStringList list = imageFileSave->SaveImage();
			listOfSavedFiles.append(list);
		}

		// save right
		{
			QString fileWithoutExtension =
				ImageFileSave::ImageNameWithoutExtension(filename) + withoutDofPostfix + "_right";
			std::shared_ptr<ImageFileSave> imageFileSave =
				ImageFileSave::create(fileWithoutExtension, fileType, rightImage, imageConfig);
			if (updateReceiver != nullptr)
			{
				QObject::connect(imageFileSave.get(),
					SIGNAL(updateProgressAndStatus(const QString &, const QString &, double)), updateReceiver,
					SLOT(slotUpdateProgressAndStatus(const QString &, const QString &, double)));
			}
			QStringList list = imageFileSave->SaveImage();
			listOfSavedFiles.append(list);
		}
	}
	else
	{
		QString fileWithoutExtension =
			ImageFileSave::ImageNameWithoutExtension(filename) + withoutDofPostfix;
		std::shared_ptr<ImageFileSave> imageFileSave =
			ImageFileSave::create(fileWithoutExtension, fileType, image, imageConfig);
		if (updateReceiver != nullptr)
		{
			QObject::connect(imageFileSave.get(),
				SIGNAL(updateProgressAndStatus(const QString &, const QString &, double)), updateReceiver,
				SLOT(slotUpdateProgressAndStatus(const QString &, const QString &, double)));
		}
		QStringList list = imageFileSave->SaveImage();
		listOfSavedFiles.append(list);
	}

	return listOfSavedFiles;
}

QStringList SaveImage(QString filename, ImageFileSave::enumImageFileType fileType,
	std::shared_ptr<cImage> image, QObject *updateReceiver)
{
	QStringList listOfSavedFiles = SaveImageChannels(filename, fileType, image, updateReceiver, "");
	listOfSavedFiles.append(SaveImageWithoutDof(image, [&](const QString &postfix)
		{ return SaveImageChannels(filename, fileType, image, updateReceiver, postfix); }));
	return listOfSavedFiles;
}

QStringList SaveImageWithoutDof(std::shared_ptr<cImage> image,
	const std::function<QStringList(const QString &postfix)> &saveFunction)
{
	QStringList listOfSavedFiles;
	if (image->IsImageWithoutDofAvailable())
	{
		image->SwapImageWithoutDof();
		image->CompileImage();
		listOfSavedFiles = saveFunction("_nodof");
		image->SwapImageWithoutDof();

		// the savers convert the image to 8 bits, so the main image is converted again
		image->CompileImage();
		image->ConvertTo8bitChar();
		image->ConvertAlphaTo8bit();
	}
	return listOfSavedFiles;
}

std::vector<sRGBA16> LoadPNG(QString filename, int &outWidth, int &outHeight)
{
	png_structp png_ptr;
	png_infop info_ptr;
	unsigned int sig_read = 8;
	int color_type, interlace_type;
	FILE *fp = OpenFile(filename.toLocal8Bit().constData(), "rb");
	if (fp == nullptr) return std::vector<sRGBA16>();

	png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);

	if (png_ptr == nullptr)
	{
		fclose(fp);
		return std::vector<sRGBA16>();
	}

	uchar sig[8];
	/* first do a quick check that the file really is a PNG image; could
	 * have used slightly more general png_sig_cmp() function instead */
	size_t bytesRead = fread(sig, 1, 8, fp);
	if (bytesRead < 8)
	{
		fclose(fp);
		png_destroy_read_struct(&png_ptr, nullptr, nullptr);
		return std::vector<sRGBA16>();
	}

	if (!png_check_sig(sig, 8))
	{
		fclose(fp);
		png_destroy_read_struct(&png_ptr, nullptr, nullptr);
		return std::vector<sRGBA16>(); /* bad signature */
	}

	info_ptr = png_create_info_struct(png_ptr);
	if (info_ptr == nullptr)
	{
		fclose(fp);
		png_destroy_read_struct(&png_ptr, nullptr, nullptr);
		return std::vector<sRGBA16>();
	}

	if (!PngReadImage(png_ptr, info_ptr, fp, int(sig_read)))
	{
		png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
		fclose(fp);
		return std::vector<sRGBA16>();
	}

	png_uint_32 width, height;
	int bit_depth;
	png_get_IHDR(
		png_ptr, info_ptr, &width, &height, &bit_depth, &color_type, &interlace_type, nullptr, nullptr);
	outWidth = width;
	outHeight = height;
	// unsigned int row_bytes = png_get_rowbytes(png_ptr, info_ptr);
	// qDebug() << width << height << bit_depth << color_type << row_bytes;

	std::vector<sRGBA16> image(outWidth * outHeight);

	png_bytepp row_pointers = png_get_rows(png_ptr, info_ptr);
	if (bit_depth == 8)
	{
		if (color_type == PNG_COLOR_TYPE_RGB)
		{
			for (int y = 0; y < outHeight; y++)
			{
				for (int x = 0; x < outWidth; x++)
				{
					unsigned char *pointer = static_cast<unsigned char *>(row_pointers[y]) + x * 3;
					sRGBA16 pixel(pointer[0] * 256, pointer[1] * 256, pointer[2] * 256, 65535);
					image[x + y * outWidth] = pixel;
				}
			}
		}
		else if (color_type == PNG_COLOR_TYPE_RGB_ALPHA)
		{
			for (int y = 0; y < outHeight; y++)
			{
				for (int x = 0; x < outWidth; x++)
				{
					unsigned char *pointer = static_cast<unsigned char *>(row_pointers[y]) + x * 4;
					sRGBA16 pixel(pointer[0] * 256, pointer[1] * 256, pointer[2] * 256, pointer[3] * 256);
					image[x + y * outWidth] = pixel;
				}
			}
		}
		if (color_type == PNG_COLOR_TYPE_GRAY)
		{
			for (int y = 0; y < outHeight; y++)
			{
				for (int x = 0; x < outWidth; x++)
				{
					unsigned char *pointer = static_cast<unsigned char *>(row_pointers[y]) + x;
					sRGBA16 pixel(pointer[0] * 256, pointer[0] * 256, pointer[0] * 256, 65535);
					image[x + y * outWidth] = pixel;
				}
			}
		}
	}
	else if (bit_depth == 16)
	{
		if (color_type == PNG_COLOR_TYPE_RGB)
		{
			for (int y = 0; y < outHeight; y++)
			{
				for (int x = 0; x < outWidth; x++)
				{
					unsigned short *pointer = reinterpret_cast<unsigned short *>(row_pointers[y]) + x * 3;
					sRGBA16 pixel(pointer[0], pointer[1], pointer[2], 65535);
					image[x + y * outWidth] = pixel;
				}
			}
		}
		else if (color_type == PNG_COLOR_TYPE_RGB_ALPHA)
		{
			for (int y = 0; y < outHeight; y++)
			{
				for (int x = 0; x < outWidth; x++)
				{
					unsigned short *pointer = reinterpret_cast<unsigned short *>(row_pointers[y]) + x * 4;
					sRGBA16 pixel(pointer[0], pointer[1], pointer[2], pointer[3]);
					image[x + y * outWidth] = pixel;
				}
			}
		}
		if (color_type == PNG_COLOR_TYPE_GRAY)
		{
			for (int y = 0; y < outHeight; y++)
			{
				for (int x = 0; x < outWidth; x++)
				{
					unsigned short *pointer = reinterpret_cast<unsigned short *>(row_pointers[y]) + x;
					sRGBA16 pixel(pointer[0], pointer[0], pointer[0], 65535);
					image[x + y * outWidth] = pixel;
				}
			}
		}
	}

	png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);

	fclose(fp);

	return image;
}

bool FileExists(const QString &path)
{
	QFileInfo check_file(path);
	return check_file.exists() && check_file.isFile();
}

namespace
{
// path with a leading "$SHARED_DIR" replaced by the shared data folder
QString SubstituteSharedDir(const QString &path)
{
	QString newPath = path;
	newPath.replace(QRegularExpression("^\\$SHARED_DIR"), systemDirectories.sharedDir);
	return newPath;
}

// other places where FilePathHelperTextures() looks for a texture with this file name
QStringList TextureAlternatePaths(const QString &fileName)
{
	return {fileName,
		systemDirectories.homeDir + "textures" + QDir::separator() + fileName,
		systemDirectories.sharedDir + "textures" + QDir::separator() + fileName,
		systemDirectories.homeDir + "mandelbulber2" + QDir::separator() + "textures" + QDir::separator()
			+ fileName,
		systemDirectories.sharedDir + "mandelbulber2" + QDir::separator() + "textures"
			+ QDir::separator() + fileName,
		systemDirectories.GetDataDirectoryUsed() + "textures" + QDir::separator() + fileName,
		systemDirectories.GetDataDirectoryUsed() + fileName,
		QFileInfo(systemData.lastSettingsFile).path() + QDir::separator() + fileName};
}
} // namespace

QString FilePathHelper(const QString &path, const QStringList &pathList)
{
	// Prefer $SHARED_DIR to a file in a directory called "$SHARED_DIR", so that
	// examples don't depend on the launch directory
	// For a relative path starting with "$SHARED_DIR", use "./$SHARED_DIR"
	QString newPath = SubstituteSharedDir(path);

	// original file was found
	if (FileExists(newPath)) return newPath;

	WriteLogCout("File " + newPath + " not found. Looking for the file in alternate locations\n", 2);

	foreach (QString alternatePath, pathList)
	{
		WriteLogCout("Looking for the file at " + alternatePath + "\n", 2);
		if (FileExists((alternatePath)))
		{
			WriteLogCout("File found at " + alternatePath + "\n", 2);
			return alternatePath;
		}
	}

	qWarning() << QString("Substitute path for %1 not found anywhere").arg(path);
	return path;
}

QString FilePathHelperTextures(const QString &path)
{
	QString nativePath = path;
	nativePath = nativePath.replace(QChar('\\'), QChar('/'));
	nativePath = QDir::toNativeSeparators(nativePath);
	QFileInfo fi(nativePath);

	return FilePathHelper(nativePath, TextureAlternatePaths(fi.fileName()));
}

QString FilePathHelperSounds(const QString &path)
{
	QString nativePath = path;
	nativePath = nativePath.replace(QChar('\\'), QChar('/'));
	nativePath = QDir::toNativeSeparators(nativePath);
	QFileInfo fi(nativePath);
	QString fileName = fi.fileName();

	QStringList pathList = {fileName,
		systemDirectories.homeDir + "sounds" + QDir::separator() + fileName,
		systemDirectories.sharedDir + "sounds" + QDir::separator() + fileName,
		systemDirectories.homeDir + "mandelbulber2" + QDir::separator() + "sounds" + QDir::separator()
			+ fileName,
		systemDirectories.sharedDir + "mandelbulber2" + QDir::separator() + "sounds" + QDir::separator()
			+ fileName,
		systemDirectories.GetDataDirectoryUsed() + "sounds" + QDir::separator() + fileName,
		systemDirectories.GetDataDirectoryUsed() + fileName,
		QFileInfo(systemData.lastSettingsFile).path() + QDir::separator() + fileName};

	return FilePathHelper(nativePath, pathList);
}

QString FilePathHelperDoc(const QString &fileName)
{
	// resolves a file from the documentation folder; some installation layouts
	// keep the docs under share/doc/mandelbulber2, others under share/mandelbulber2/doc
	QStringList pathList = {systemDirectories.docDir + fileName,
		systemDirectories.sharedDir + "doc" + QDir::separator() + fileName,
		systemDirectories.sharedDir + "doc" + QDir::separator() + "mandelbulber2" + QDir::separator()
			+ fileName,
		systemDirectories.sharedDir + "mandelbulber2" + QDir::separator() + "doc" + QDir::separator()
			+ fileName};
	for (const QString &path : pathList)
	{
		if (FileExists(path)) return path;
	}
	return fileName;
}

// removes the characters that are not 7-bit ASCII, which some OpenCL compilers reject
QByteArray StripNonAscii(const QByteArray &data)
{
	QByteArray result;
	result.reserve(data.size());
	for (char c : data)
	{
		if (static_cast<unsigned char>(c) < 128)
		{
			result.append(c);
		}
	}
	return result;
}

QByteArray LoadUtf8TextFromFile(const QString &fileName)
{
	QFile file(fileName);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		qCritical() << "Cant open text file: " << fileName << " error: " << file.errorString();
		return QByteArray();
	}
	else
	{
		QTextStream in(&file);
		QString text;
		text = in.readAll();
		file.close();
		return text.toUtf8();
	}
}

QString AnimatedFileName(
	const QString &filenameString, int frame, const QList<QString> *netRenderTextureList)
{
	QString outFilename = filenameString;
	if (filenameString.contains('%'))
	{
		int firstPercent = filenameString.indexOf('%');
		int numberOfPercents = 1;

		for (int i = firstPercent; i < filenameString.length(); i++)
		{
			if (filenameString.at(i) != '%')
			{
				numberOfPercents = i - firstPercent;
				break;
			}
		}

		QString numberString = QString("%1").arg(frame, numberOfPercents, 10, QChar('0'));

		for (int i = firstPercent; i < firstPercent + numberOfPercents; i++)
		{
			outFilename[i] = numberString[i - firstPercent];
		}

		// looking for the texture in NetRender
		if (netRenderTextureList)
		{
			if (netRenderTextureList->length() > 0)
			{
				int maxLookupIndex = pow(10, numberOfPercents);

				for (int index = 0; index < maxLookupIndex; index++)
				{
					QString tempFilename = filenameString;
					for (int i = firstPercent; i < firstPercent + numberOfPercents; i++)
					{
						QString tempNumberString = QString("%1").arg(index, numberOfPercents, 10, QChar('0'));
						tempFilename[i] = tempNumberString[i - firstPercent];
					}

					if (netRenderTextureList->contains(tempFilename))
					{
						return tempFilename;
					}
				}
			}
		}
		else if (!FileExists(SubstituteSharedDir(outFilename)))
		{
			// The file for this frame doesn't exist: make the sequence which exists a loop. The
			// sequence doesn't have to start at 0 (issue #830), and it may be in one of the folders
			// where FilePathHelperTextures() looks for textures.
			const QString patternFileName = QFileInfo(filenameString).fileName();
			const int percentInFileName = patternFileName.indexOf('%');
			if (percentInFileName >= 0)
			{
				QStringList patternPaths = {SubstituteSharedDir(filenameString)};
				patternPaths.append(TextureAlternatePaths(patternFileName));

				for (int p = 0; p < patternPaths.size(); p++)
				{
					QFileInfo patternInfo(patternPaths[p]);
					QDir dir = patternInfo.absoluteDir();
					if (!dir.exists()) continue;

					QString nameFilter = patternFileName;
					nameFilter.replace(QChar('%'), QChar('?'));
					const QStringList fileList = dir.entryList({nameFilter}, QDir::Files, QDir::Name);

					// '?' matches any character, so only files with a number count
					int minIndex = -1;
					int maxIndex = -1;
					for (const QString &file : fileList)
					{
						const QString indexText = file.mid(percentInFileName, numberOfPercents);
						bool onlyDigits = indexText.length() == numberOfPercents;
						for (const QChar &c : indexText)
							onlyDigits = onlyDigits && c.isDigit();
						if (!onlyDigits) continue;

						const int index = indexText.toInt();
						if (minIndex < 0 || index < minIndex) minIndex = index;
						if (index > maxIndex) maxIndex = index;
					}
					if (minIndex < 0) continue;

					// frames minIndex ... maxIndex use their own files, and the others repeat them
					const int length = maxIndex + 1 - minIndex;
					const int frameModulo = minIndex + ((frame - minIndex) % length + length) % length;

					numberString = QString("%1").arg(frameModulo, numberOfPercents, 10, QChar('0'));
					if (p == 0)
					{
						// keep the path as it was given (relative or with $SHARED_DIR)
						for (int i = firstPercent; i < firstPercent + numberOfPercents; i++)
						{
							outFilename[i] = numberString[i - firstPercent];
						}
					}
					else
					{
						QString fileName = patternFileName;
						for (int i = 0; i < numberOfPercents; i++)
						{
							fileName[percentInFileName + i] = numberString[i];
						}
						outFilename = dir.filePath(fileName);
					}
					break;
				}
			}
		}
	}

	return outFilename;
}

sAnimatedTextureFrames AnimatedTextureFrames(int frameNo, double speed, bool blend)
{
	// position in the image sequence: speed 1.0 uses the next image for each animation frame, 0.5
	// moves by half an image per frame (issue #704). The small epsilon keeps products such as
	// 0.29 * 100 on 29 instead of 28.999...
	const double position = frameNo * speed;
	sAnimatedTextureFrames frames;
	frames.first = int(floor(position + 1e-9));
	frames.second = frames.first;
	frames.weight = 0.0;

	// with blending, a position between two images mixes them linearly
	const double fraction = position - frames.first;
	if (blend && fraction > 1e-9)
	{
		frames.second = frames.first + 1;
		frames.weight = fraction;
	}
	return frames;
}

bool fileTouch(const QString &filePath)
{
	QFile file(filePath);
	if (!file.open(QIODevice::ReadWrite))
	{
		return false;
	}
	const quint64 size = file.size();
	file.seek(size);
	file.write(QByteArray(1, '0'));
	file.resize(size);
	return true;
}

QString EnsureFileExtension(const QString &fileName, const QString &extension)
{
	if (fileName.isEmpty() || fileName.endsWith("." + extension, Qt::CaseInsensitive))
		return fileName;
	if (fileName.endsWith('.')) return fileName + extension;
	return fileName + "." + extension;
}

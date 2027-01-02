/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-22 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Sebastian Jennen (jenzebas@gmail.com)
 *
 * file image class to store different image file formats
 *
 * Each image file type derives ImageFileSave and implements the SaveImage
 * method to store the image data with the corresponding file format
 *
 */

#ifndef MANDELBULBER2_SRC_FILE_IMAGE_HPP_
#define MANDELBULBER2_SRC_FILE_IMAGE_HPP_

#include <memory>
#include <utility>

#include <QImage>
#include <QMap>
#include <QObject>
#include <QString>

#include "color_structures.hpp"

// custom includes
#ifdef USE_EXR
#include <ImfHeader.h>
#include <ImfFrameBuffer.h>
#endif // USE_EXR
extern "C"
{
#include <png.h>
}

/**********************************************************/
// source of libraries:
// libpng: http://www.libpng.org/pub/png/libpng.html
/**********************************************************/

// forward declarations
class cImage;

class ImageFileSave : public QObject
{
	Q_OBJECT

public:
	enum enumImageFileType
	{
		IMAGE_FILE_TYPE_PNG = 0,
		IMAGE_FILE_TYPE_JPG = 1,
		IMAGE_FILE_TYPE_EXR = 2,
		IMAGE_FILE_TYPE_TIFF = 3,
		// NOTE: the combo boxes in the animation dock index items by this enum order,
		// so a new format must always be appended at the end
		IMAGE_FILE_TYPE_JXL = 4,
		IMAGE_FILE_TYPE_HDR = 5
	};

	enum enumImageContentType
	{
		// rgb color
		IMAGE_CONTENT_COLOR = 0,

		// alpha channel / opacity
		IMAGE_CONTENT_ALPHA = 1,

		// depth of the image pixels, distance to the spectator
		IMAGE_CONTENT_ZBUFFER = 2,

		// direction vector of the surface normal with vector (x,y,z) ~> (r,g,b)
		// x E[-1,1], y E[-1,1], z E[0,1] and rgb channels xyz mapped to full range of selected quality
		// see reference Normal maps at
		// https://www.blender.org/manual/render/blender_render/textures/influence/material/bump_and_normal.html
		IMAGE_CONTENT_NORMAL = 3,

		IMAGE_CONTENT_SPECULAR = 4,

		IMAGE_CONTENT_DIFFUSE = 5,

		IMAGE_CONTENT_WORLD_POSITION = 6,

		IMAGE_CONTENT_NORMAL_WORLD = 7,

		IMAGE_CONTENT_SHADOWS = 8,

		IMAGE_CONTENT_GLOBAL_ILLUMINATION = 9,

		IMAGE_CONTENT_NOT_DENOISED = 10,

		// colour image from before the DOF effect
		IMAGE_CONTENT_WITHOUT_DOF = 11,

		IMAGE_CONTENT_AMBIENT_OCCLUSION = 12
	};

	enum enumImageChannelQualityType
	{
		IMAGE_CHANNEL_QUALITY_8 = 0,
		IMAGE_CHANNEL_QUALITY_16 = 1,
		IMAGE_CHANNEL_QUALITY_32 = 2
	};

	struct structSaveImageChannel
	{
		structSaveImageChannel()
				: contentType(enumImageContentType(0)),
					channelQuality(enumImageChannelQualityType(0)),
					postfix("")
		{
		}
		structSaveImageChannel(enumImageContentType _contentType,
			enumImageChannelQualityType _channelQuality, QString _postfix)
				: contentType(_contentType), channelQuality(_channelQuality), postfix(std::move(_postfix))
		{
		}

		enumImageContentType contentType;
		enumImageChannelQualityType channelQuality;
		QString postfix;
	};

	typedef QMap<enumImageContentType, structSaveImageChannel> ImageConfig;
	static QString ImageFileExtension(enumImageFileType imageFileType);
	static QString ImageChannelName(enumImageContentType imageContentType);
	static QStringList ImageChannelNames();
	static QString ImageNameWithoutExtension(QString path);
	static enumImageFileType ImageFileType(QString imageFileExtension);
	// some formats need a library, which this build of the program may not have
	static bool IsSupported(enumImageFileType fileType);
	static std::shared_ptr<ImageFileSave> create(QString filename, enumImageFileType fileType,
		std::shared_ptr<cImage> image, ImageConfig imageConfig);
	virtual QStringList SaveImage() = 0;
	virtual QString getJobName() = 0;
	static const uint64_t SAVE_CHUNK_SIZE = 64;
	QString CreateFullFileNameAndMakeDir(const QString &filename, enumImageContentType contentType,
		const QString &postfix, const QString extension);

protected:
	QString filename;
	std::shared_ptr<cImage> image;
	ImageConfig imageConfig;
	enumImageContentType currentChannelKey;
	int currentChannel;
	int totalChannel;

	ImageFileSave(QString filename, std::shared_ptr<cImage> image, ImageConfig imageConfig);

	// the image without DOF is saved by the colour channel code from its own compiled image
	static structSaveImageChannel WithoutDofAsColorChannel(const structSaveImageChannel &channel);

	void updateProgressAndStatusChannel(double progress);
	void updateProgressAndStatusStarted();
	void updateProgressAndStatusFinished();

signals:
	void updateProgressAndStatus(const QString &text, const QString &progressText, double progress);
};

class ImageFileSavePNG : public ImageFileSave
{
	Q_OBJECT
public:
	ImageFileSavePNG(QString filename, std::shared_ptr<cImage> image, ImageConfig imageConfig)
			: ImageFileSave(filename, image, imageConfig)
	{
		hasAppendAlphaCustom = false;
		appendAlphaCustom = false;
	}
	void SetAppendAlphaCustom(bool _appendAlphaCustom)
	{
		appendAlphaCustom = _appendAlphaCustom;
		hasAppendAlphaCustom = true;
	}
	QStringList SaveImage() override;
	QString getJobName() override { return tr("Saving %1").arg("PNG"); }
	void SavePNG(QString filename, std::shared_ptr<cImage> image, structSaveImageChannel imageChannel,
		bool appendAlpha = false);
	static void SavePNG16(QString filename, int width, int height, sRGB16 *image16);
	static void SaveFromTilesPNG16(const char *filename, int width, int height, int tiles);
	static bool SavePNGQtBlackAndWhite(
		QString filename, const unsigned char *image, int width, int height);
	static bool SavePNGQtGreyscale(
		QString filename, const unsigned char *image, int width, int height);
	void SavePngRgbPixel(
		structSaveImageChannel imageChannel, char *colorPtr, sRGBFloat pixel, bool signedInput);

private:
	bool hasAppendAlphaCustom;
	bool appendAlphaCustom;
};

class ImageFileSaveJPG : public ImageFileSave
{
	Q_OBJECT
public:
	ImageFileSaveJPG(QString filename, std::shared_ptr<cImage> image, ImageConfig imageConfig)
			: ImageFileSave(filename, image, imageConfig)
	{
	}
	QStringList SaveImage() override;
	QString getJobName() override { return tr("Saving %1").arg("JPG"); }
	static bool SaveJPEGQt(QString filename, unsigned char *image, int width, int height, int quality,
		QMap<QString, QString> meta = {});
	static bool SaveJPEGQtGreyscale(QString filename, unsigned char *image, int width, int height,
		int quality, QMap<QString, QString> meta = {});
	bool SaveJPEGQt32(QString filename, structSaveImageChannel imageChannel, int width, int height,
		int quality, QMap<QString, QString> meta = {});
};

#ifdef USE_TIFF
class ImageFileSaveTIFF : public ImageFileSave
{
	Q_OBJECT
public:
	ImageFileSaveTIFF(QString filename, std::shared_ptr<cImage> image, ImageConfig imageConfig)
			: ImageFileSave(filename, image, imageConfig)
	{
	}
	QStringList SaveImage() override;
	QString getJobName() override { return tr("Saving %1").arg("TIFF"); }
	bool SaveTIFF(QString filename, std::shared_ptr<cImage> image,
		structSaveImageChannel imageChannel, bool appendAlpha = false);
	void SaveTiffRgbPixel(structSaveImageChannel imageChannel, char *colorPtr, sRGBFloat pixel);
};
#endif /* USE_TIFF */

#ifdef USE_JXL
/**
 * JPEG XL saver: 8/16 bit integer and 32 bit float output, alpha channel
 * (interleaved or as a separate file) and HDR transfer modes driven by the
 * jxl_hdr_mode application parameter. The float modes run the image through
 * the same brightness/contrast/saturation/hdr adjustments as the screen, so
 * they match what the user sees while keeping the values above 1.0:
 * 0 - SDR (sRGB transfer, adjusted and gamma corrected buffers),
 * 1 - float HDR (sRGB transfer, unclamped screen matched values),
 * 2 - PQ (SMPTE ST 2084) with BT.2100 primaries for HDR displays; the screen
 *     matched code values are decoded to light and then encoded with the PQ
 *     curve, the SDR white sits at the jxl_sdr_white_nits luminance
 */
class ImageFileSaveJXL : public ImageFileSave
{
	Q_OBJECT
public:
	ImageFileSaveJXL(QString filename, std::shared_ptr<cImage> image, ImageConfig imageConfig)
			: ImageFileSave(filename, image, imageConfig)
	{
	}
	QStringList SaveImage() override;
	QString getJobName() override { return tr("Saving %1").arg("JPEG XL"); }

private:
	/**
	 * Packs one image channel into a buffer matching the requested bit depth and
	 * encodes it as a single JPEG XL frame.
	 * @param fullFilename target path including .jxl extension
	 * @param sourceImage image to save (the main image or the image without DOF)
	 * @param imageChannel channel configuration (content type + quality)
	 * @param alphaPresent append the 16 bit alpha as interleaved 4th component (color only)
	 */
	bool SaveJxlChannel(const QString &fullFilename, std::shared_ptr<cImage> sourceImage,
		structSaveImageChannel imageChannel, bool alphaPresent);
	/**
	 * Low level libjxl encoder call for one already packed frame.
	 * @param mainChannels number of main channels: 1 (gray) or 3 (rgb)
	 * @param dataType JxlDataType cast to int (uint8/uint16/float)
	 * @param buffer interleaved RGBA/RGB/grayA pixel data, bufferSize in bytes
	 * @param contentType used to choose color encoding (data channels stay linear)
	 */
	bool EncodeJxl(const QString &fullFilename, uint64_t width, uint64_t height, int mainChannels,
		bool alphaPresent, enumImageContentType contentType, int dataType, int bitsPerSample,
		const void *buffer, size_t bufferSize);
};

/**
 * Decodes a JPEG XL file into an 8-bit image for UI previews, e.g. the
 * animation player (Qt has no built-in JPEG XL support). Only the first
 * frame of the codestream is read; HDR values above the display white are
 * clamped to full range. Alpha is kept when the frame stores one.
 * @param filename path to a .jxl file
 * @param image output image, Format_RGB888 or Format_RGBA8888 (cleared on failure)
 * @return false when the file cannot be opened or decoded
 */
bool ImageFileLoadJXL(const QString &filename, QImage &image);
#endif /* USE_JXL */

/**
 * Radiance HDR saver (*.hdr, classic RGBE with run-length encoding). The color
 * channel stores the scene linear float buffer, so values above 1.0 are kept.
 * The format has no alpha channel, therefore the alpha (and other single value
 * channels) are saved as separate grayscale-like files. Quality settings are
 * ignored since RGBE precision is fixed by the format.
 */
class ImageFileSaveHDR : public ImageFileSave
{
	Q_OBJECT
public:
	ImageFileSaveHDR(QString filename, std::shared_ptr<cImage> image, ImageConfig imageConfig)
			: ImageFileSave(filename, image, imageConfig)
	{
	}
	QStringList SaveImage() override;
	QString getJobName() override { return tr("Saving %1").arg("HDR"); }

private:
	/**
	 * Builds the float pixel buffer for one channel and saves it as an RGBE file.
	 * @param fullFilename target path including .hdr extension
	 * @param imageChannel channel configuration (content type decides the source buffer)
	 */
	bool SaveHdrChannel(const QString &fullFilename, structSaveImageChannel imageChannel);
};

#ifdef USE_EXR
class ImageFileSaveEXR : public ImageFileSave
{
	Q_OBJECT
public:
	ImageFileSaveEXR(QString filename, std::shared_ptr<cImage> image, ImageConfig imageConfig)
			: ImageFileSave(filename, image, imageConfig)
	{
	}
	QStringList SaveImage() override;
	QString getJobName() override { return tr("Saving %1").arg("EXR"); }
	void SaveEXR(QString filename, std::shared_ptr<cImage> image,
		QMap<enumImageContentType, structSaveImageChannel> imageConfig);
	void SaveExrRgbChannel(QStringList names, structSaveImageChannel imageChannel,
		Imf::Header *header, Imf::FrameBuffer *frameBuffer, uint64_t width, uint64_t height,
		std::vector<char> *imageBuffer);
};
#endif /* USE_EXR */

#endif /* MANDELBULBER2_SRC_FILE_IMAGE_HPP_ */

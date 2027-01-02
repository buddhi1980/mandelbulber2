/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * distance points export - reads 3d points from a CSV file, evaluates the scene
 * distance estimator (the same CalculateDistance() used by the ray marcher) for
 * every point and writes the estimated distances back to a CSV file. Supports
 * still, keyframe and flight animation modes; the input may carry an optional
 * per-row frame number.
 */

#ifndef MANDELBULBER2_SRC_DISTANCE_POINTS_EXPORT_HPP_
#define MANDELBULBER2_SRC_DISTANCE_POINTS_EXPORT_HPP_

#include <memory>
#include <vector>

#include <QLocale>
#include <QObject>
#include <QString>

#include "algebra.hpp"

class cAnimationFrames;
class cFractalContainer;
class cKeyframes;
class cParameterContainer;

// one row of the input CSV: query point plus its (optional) animation frame
struct sDistanceQueryRow
{
	CVector3 point;
	int frame = 0;
	bool hasFrame = false; // true when the row carried a frame column
	bool valid = false;		 // false when the row could not be parsed
	QString rawLine;			 // trimmed input line, echoed in the output CSV
	int fieldCount = 0;		 // number of ';' separated fields in rawLine
	// results, valid after Process()
	double distance = 0.0;
	int iters = 0;
	int objectId = -1;
	bool inside = false;
};

// work modes; they mirror the CLI animation selection: still scene, keyframe
// animation (gKeyframes) or flight animation (gAnimFrames)
enum class enumDistanceMode
{
	stillMode,
	keyframeMode,
	flightMode,
};

class cDistancePointsExport : public QObject
{
	Q_OBJECT

public:
	cDistancePointsExport(const QString &inputFile, const QString &outputFile, enumDistanceMode mode,
		std::shared_ptr<cKeyframes> keyframes, std::shared_ptr<cAnimationFrames> animFrames,
		QObject *parent = nullptr);

	// loads the CSV, groups rows by frame, applies the animation state for every
	// frame, computes the distance estimates and writes the result CSV.
	// Returns false with an explanatory errorMessage on fatal problems (input
	// file missing/unparsable, no usable rows, output file not writable).
	bool Process(QString *errorMessage);

	// CSV conventions (see also the tool tips in the CLI help):
	//  - field separator is ';' so that the locale decimal separator (e.g. ',' in
	//    pl_PL) cannot collide with it;
	//  - numbers are parsed/formatted with the given locale;
	//  - columns: x;y;z and optionally frame;
	//  - lines starting with '#' are comments; a non-numeric first line is
	//    treated as a header.
	static bool ParseInputCsv(const QString &fileName, const QLocale &locale,
		std::vector<sDistanceQueryRow> *rows, QStringList *warnings, QString *errorMessage);

	// formats a number with the locale decimal separator, fixed significant digits
	static QString formatNumber(double value, const QLocale &locale);

signals:
	void updateProgressAndStatus(
		const QString &header, const QString &progressTxt, double percentDone);
	void finished();

private:
	// work sizes for the QtConcurrent chunking: lines per parse chunk, points
	// per DE chunk (the DE cost per point varies a lot, so this stays small),
	// and rows per formatted output block
	static constexpr size_t kParseChunkLines = 4096;
	static constexpr size_t kQueryChunkPoints = 32;
	static constexpr size_t kFormatChunkRows = 16384;

	// applies the animation state for one frame to the (already cloned) containers;
	// returns false when the frame number is invalid for the selected mode
	bool applyAnimationFrame(int frame, std::shared_ptr<cParameterContainer> par,
		std::shared_ptr<cFractalContainer> fractalPar, QString *errorMessage) const;

	// computes DE for all valid rows of one frame group (OpenMP parallel);
	// the scene is rebuilt from the given (already frame-applied) containers, so
	// animated transforms and parameters are respected
	bool computeFrame(const std::vector<size_t> &rowIndexes, std::vector<sDistanceQueryRow> *rows,
		std::shared_ptr<cParameterContainer> par, std::shared_ptr<cFractalContainer> fractalPar,
		QString *errorMessage) const;

	QString inputFile;
	QString outputFile;
	enumDistanceMode mode;
	std::shared_ptr<cKeyframes> keyframes;
	std::shared_ptr<cAnimationFrames> animFrames;
};

#endif /* MANDELBULBER2_SRC_DISTANCE_POINTS_EXPORT_HPP_ */

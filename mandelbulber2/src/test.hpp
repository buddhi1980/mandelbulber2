/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-20 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Sebastian Jennen (jenzebas@gmail.com), Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * class for testing mandelbulber functionality on the cli
 */

#ifndef MANDELBULBER2_SRC_TEST_HPP_
#define MANDELBULBER2_SRC_TEST_HPP_

#include <QWidget>
#include <QtTest/QtTest>

class Test : public QObject
{
	Q_OBJECT
public:
	enum enumTestMode
	{
		simpleTestMode,
		benchmarkTestMode
	};
	Test(enumTestMode _testMode, int _difficulty = 10, QString _exampleOutputPath = "")
	{
		testMode = _testMode;
		difficulty = _difficulty;
		exampleOutputPath = _exampleOutputPath;
	}
	bool IsBenchmarking() const { return testMode == enumTestMode::benchmarkTestMode; }

private:
	static QString testFolder();
	enumTestMode testMode;
private slots:
	void settingsIterationLimit() const;

private:
	/* difficulty for the benchmark: 1 -> very easy, > 20 -> very hard, 10 -> default */
	int difficulty;

private slots:
	void settingsTextValues() const;
	void settingsAnimatedText() const;

private:
	QString exampleOutputPath;

	void renderExamples() const;
	void testFlight() const;
	void testKeyframe() const;
	void renderSimple() const;
	void renderImageSave() const;
	void regressionScenes() const;

private slots:
	static void init();
	void endOfAnimationRange() const;
	static void cleanup();
	void renderExamplesWrapper() const;
	void exportCameraPath() const;
	void netrender();
	void netRenderFileDestination() const;
	void netRenderFileNameTraversal() const;
	void customFormulaKleinianBailout() const;
	void netRenderLineDataSize() const;
	void testFlightWrapper() const;
	void testMorphSplineEnds() const;
	void testKeyframeWrapper() const;
	void settingsAuthorText() const;
	void migrateUnusedFormulaSlots() const;
	void settingsFramesColumns() const;
	void renderSimpleWrapper() const;
	void newFormulas_data() const;
	void newFormulas() const;
	void renderSceneWithoutObjects() const;
	void randomLightsDistributionShape() const;
	void testImageSaveWrapper() const;
	void audioBufferToMono() const;
	void beatDetection() const;
	void audioSync() const;
	void regressionScenesWrapper() const;
	void netRenderCacheCleanup() const;
	void animatedFileName() const;
	void numberLocale() const;
	void ensureFileExtension() const;
	void distancePointsCsv() const;
	void animatedTextureFrames() const;
	void textureBlend() const;
	void schedulerLineNumberBounds() const;
	void colorGradientFromString() const;
};

#endif /* MANDELBULBER2_SRC_TEST_HPP_ */

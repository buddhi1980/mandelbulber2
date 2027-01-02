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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * cThumbnailWidget - promoted QWidget for displaying of fractals in an auto-rendering thumbnail
 *
 * This class holds an cImage and fractal settings can be assigned with AssignParameters().
 * The class then asynchronously renders the fractal as a thumbnail and displays it.
 * The fractal thumbnails can also be cached in filesystem for faster loading.
 * Signals for progress and render finish can be connected, see also usage in PreviewFileDialog.
 */

#ifndef MANDELBULBER2_QT_THUMBNAIL_WIDGET_H_
#define MANDELBULBER2_QT_THUMBNAIL_WIDGET_H_

#include <qprogressbar.h>

#include <memory>

#include <QElapsedTimer>
#include <QWidget>

// forward declarations
class cParameterContainer;
class cFractalContainer;
class cImage;

class cThumbnailWidget : public QWidget
{
	Q_OBJECT
public:
	cThumbnailWidget(QWidget *parent = nullptr);
	cThumbnailWidget(int _width, int _height, double _oversample, QWidget *parent = nullptr);
	~cThumbnailWidget() override;
	void Init(QWidget *parent);
	void SetSize(int _width, int _height, double _oversample);
	// Assigns fractal parameters for the thumbnail. When respectThumbnailsPreference is
	// true, the global "thumbnails_with_opencl" preference decides whether OpenCL may be
	// used (custom formulas always require it and override this). Callers that offer their
	// own engine selection (e.g. cSettingsBrowser) should pass false.
	// Returns false when the parameters are the same as before, so nothing will be rendered and
	// signalFinished() will not be emitted.
	bool AssignParameters(std::shared_ptr<const cParameterContainer> _params,
		std::shared_ptr<const cFractalContainer> _fractal, bool respectThumbnailsPreference = true);
	void UseOneCPUCore(bool onlyOne) { useOneCPUCore = onlyOne; }
	void UseForandomizer(bool _useForrandomizer) { useForrandomizer = _useForrandomizer; }
	// a version rejected by signalZeroDistance() doesn't replace the picture of the previous one
	void KeepImageOnZeroDistance() { keepImageOnZeroDistance = true; }
	void DisableTimer() { disableTimer = true; }
	void DisableRenderOnPaint() { disableRenderOnPaint = true; }
	void DisableThumbnailCache() { disableThumbnailCache = true; }
	void SetSettingsFile(const QString &file) { settingsFile = file; }
	bool IsRendered() const { return isFullyRendered; }
	// true if the last rendering ended with an error, so the picture is not usable
	bool IsRenderingFailed() const { return renderingFailed; }
	std::shared_ptr<cImage> GetImage() { return image; };
	QString GetThumbnailFileName() const;
	void StopRequest() { stopRequest = true; }
	// Stops the rendering. A rendering which didn't start yet is canceled, so it won't start later.
	// Returns true if assigned parameters were canceled (the widget still shows the previous image).
	bool CancelRender();
	bool IsRenderPending() const { return isRenderPending; }
	// true until the thread of the last render job is finished
	bool IsRenderJobRunning() const { return finishedJobId != lastJobId; }

	static int instanceCount;
	int instanceIndex;

private:
	void paintEvent(QPaintEvent *event) override;
	void StopRenderJob(int jobId);

private slots:
	void slotFullyRendered();
	void slotRandomRender();

public slots:
	void slotSetMinimumSize(int width, int height);
	void slotRender();

private:
	std::shared_ptr<cImage> image;
	std::shared_ptr<cParameterContainer> params;
	std::shared_ptr<cFractalContainer> fractal;
	int tWidth;
	int tHeight;
	double oversample;
	QString hash;
	QString oldHash;
	QProgressBar *progressBar;
	bool stopRequest;
	bool isRendered;
	bool isRenderPending; // assigned parameters are waiting for start of rendering
	bool isFullyRendered;
	bool hasParameters;
	bool useOneCPUCore;
	bool disableTimer;
	bool disableRenderOnPaint = false;
	bool disableThumbnailCache;
	bool useForrandomizer;
	bool keepImageOnZeroDistance = false;
	int lastJobId = 0; // number of the last started render job
	int finishedJobId = 0;
	QString settingsFile;
	// timer for random trigger for rendering (renders thumbnail even when is not visible)
	QTimer *timer;
	QElapsedTimer renderingTimeTimer;
	bool renderingFailed = false;
	int renderNumber = 0; // to ignore the end of an older render job

protected:
	double lastRenderTime;

signals:
	void renderRequest();
	void thumbnailRendered();
	void updateProgressAndStatus(const QString &text, const QString &progressText, double progress);
	void settingsChanged();
	void signalZeroDistance();
	void signalTotalRenderTime(double seconds);
	void signalFinished();
};

#endif /* MANDELBULBER2_QT_THUMBNAIL_WIDGET_H_ */

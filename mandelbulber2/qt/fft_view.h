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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * cFFTView - promoted QWidget for displaying of fft audio course
 */

#ifndef MANDELBULBER2_QT_FFT_VIEW_H_
#define MANDELBULBER2_QT_FFT_VIEW_H_

#include <memory>

#include <QPointer>
#include <QWidget>

// forward declarations
class cAudioTrack;
class QScrollBar;

class cFFTView : public QWidget
{
	Q_OBJECT

public:
	cFFTView(QWidget *parent);
	~cFFTView() override;

	void AssignAudioTrack(const std::shared_ptr<cAudioTrack> audiotrack);
	// scroll bar for scrolling the spectrum vertically. It is a child of a narrow column widget next
	// to the view and is kept at the height of the view.
	void SetScrollBar(QScrollBar *_scrollBar);

public slots:
	void slotFreqChanged(double midFreq, double bandwidth);

private slots:
	void slotScrollBarValueChanged(int value);

private:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void moveEvent(QMoveEvent *event) override;
	void wheelEvent(QWheelEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;

	void emitNewFrequencyBand(double freq1, double freq2);
	int MaxScrollOffset() const;
	void SetScrollOffset(int offset);
	void UpdateScrollBar();
	double FrequencyPerRow() const;
	int FrequencyToY(double frequency) const;
	double YToFrequency(int y) const;

	QImage fftImage;
	int numberOfFrames;
	double framesPerSecond;
	int sampleRate;

	// number of spectrum rows hidden below the bottom edge of the view (0: 0 Hz at the bottom)
	int scrollOffset;
	QPointer<QScrollBar> scrollBar;

	double lowFreq;
	double highFreq;

	double firstClickedFreqValue;
signals:
	void newFrequencySelected(double mid, double width);
};

#endif /* MANDELBULBER2_QT_FFT_VIEW_H_ */

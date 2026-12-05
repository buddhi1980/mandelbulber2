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

#include "fft_view.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>

#include "src/audio_fft_data.h"
#include "src/audio_track.h"

// QMouseEvent::y() is deprecated since Qt 6.0; position() is the replacement.
// The fallback keeps this file compilable with Qt < 6.0.
static inline int mouseLocalY(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	return int(event->position().y());
#else
	return event->y();
#endif
}
#include "src/write_log.hpp"

// the spectrum image has one row per FFT bin, 0 Hz at the bottom. It is drawn unscaled.
static const int spectrumHeight = cAudioFFTData::fftSize / 2;
// rows scrolled by one step of the scroll bar arrows
static const int scrollStep = 16;

cFFTView::cFFTView(QWidget *parent) : QWidget(parent)
{
	numberOfFrames = 0;
	framesPerSecond = 30.0;
	lowFreq = 0.0;
	highFreq = 0.0;
	sampleRate = 0;
	firstClickedFreqValue = 0.0;
	scrollOffset = 0;
}

cFFTView::~cFFTView()
{
	// nothing needed here
}

void cFFTView::AssignAudioTrack(const std::shared_ptr<cAudioTrack> audiotrack)
{

	if (audiotrack && audiotrack->isLoaded())
	{
		numberOfFrames = audiotrack->getNumberOfFrames();
		framesPerSecond = audiotrack->getFramesPerSecond();
		sampleRate = audiotrack->getSampleRate();

		setFixedWidth(numberOfFrames);

		const int height = spectrumHeight;

		fftImage = QImage(QSize(numberOfFrames, height), QImage::Format_RGB32);

		for (int x = 0; x < numberOfFrames; x++)
		{
			cAudioFFTData fftFrame = audiotrack->getFFTSample(x);
			for (int y = 0; y < height; y++)
			{
				int y2 = height - y - 1;
				float value = 10.0f * fftFrame.data[y] / audiotrack->getMaxFft();

				QRgb pixel;
				if (value < 0.5f)
				{
					pixel = qRgba(0, int(value * 510), 0, 255);
				}
				else
				{
					if (value > 1.0f) value = 1.0f;
					pixel = qRgba(int((value - 0.5f) * 510), 255, 0, 255);
				}

				QRgb *line = reinterpret_cast<QRgb *>(fftImage.scanLine(y2));
				line[x] = pixel;
			}
		}

		// a new track starts with the low frequencies in view
		SetScrollOffset(0);
		WriteLog("FFTView created", 2);
	}
	else
	{
		fftImage = QImage();
	}
}

void cFFTView::SetScrollBar(QScrollBar *_scrollBar)
{
	scrollBar = _scrollBar;
	if (!scrollBar) return;

	QWidget *column = scrollBar->parentWidget();
	column->setFixedWidth(scrollBar->sizeHint().width());
	column->installEventFilter(this);
	connect(scrollBar, &QScrollBar::valueChanged, this, &cFFTView::slotScrollBarValueChanged);
	UpdateScrollBar();
}

int cFFTView::MaxScrollOffset() const
{
	return std::max(0, spectrumHeight - height());
}

void cFFTView::SetScrollOffset(int offset)
{
	scrollOffset = qBound(0, offset, MaxScrollOffset());
	UpdateScrollBar();
	update();
}

void cFFTView::UpdateScrollBar()
{
	if (!scrollBar) return;

	// place the scroll bar next to the view, at the same height
	QWidget *column = scrollBar->parentWidget();
	const int top = mapTo(window(), QPoint(0, 0)).y() - column->mapTo(window(), QPoint(0, 0)).y();
	scrollBar->setGeometry(0, top, column->width(), height());

	// value 0 shows the top of the spectrum (highest frequencies), the maximum shows 0 Hz at the
	// bottom
	const QSignalBlocker blocker(scrollBar);
	const int maxOffset = MaxScrollOffset();
	scrollBar->setRange(0, maxOffset);
	scrollBar->setPageStep(height());
	scrollBar->setSingleStep(scrollStep);
	scrollBar->setValue(maxOffset - scrollOffset);
	scrollBar->setEnabled(maxOffset > 0);
}

void cFFTView::slotScrollBarValueChanged(int value)
{
	SetScrollOffset(MaxScrollOffset() - value);
}

// the image, the band overlay, the labels and the mouse all use this mapping: row y of the view
// shows the frequency (height() + scrollOffset - y) * FrequencyPerRow()
double cFFTView::FrequencyPerRow() const
{
	return double(sampleRate) / double(cAudioFFTData::fftSize);
}

int cFFTView::FrequencyToY(double frequency) const
{
	if (sampleRate <= 0) return height();
	return height() + scrollOffset - int(frequency / FrequencyPerRow());
}

double cFFTView::YToFrequency(int y) const
{
	return double(height() + scrollOffset - y) * FrequencyPerRow();
}

void cFFTView::slotFreqChanged(double midFreq, double bandwidth)
{
	lowFreq = midFreq - bandwidth * 0.5;
	highFreq = midFreq + bandwidth * 0.5;
	update();
}

void cFFTView::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	// keeps the frequency at the bottom edge when possible
	SetScrollOffset(scrollOffset);
}

void cFFTView::moveEvent(QMoveEvent *event)
{
	QWidget::moveEvent(event);
	UpdateScrollBar();
}

bool cFFTView::eventFilter(QObject *watched, QEvent *event)
{
	if (scrollBar && watched == scrollBar->parentWidget()
			&& (event->type() == QEvent::Resize || event->type() == QEvent::Move))
	{
		UpdateScrollBar();
	}
	return QWidget::eventFilter(watched, event);
}

void cFFTView::wheelEvent(QWheelEvent *event)
{
	const QPoint delta = event->angleDelta();
	if (std::abs(delta.y()) < std::abs(delta.x()))
	{
		// the horizontal wheel scrolls the time line
		event->ignore();
		return;
	}
	// the vertical wheel scrolls the frequencies, wheel up shows higher frequencies
	SetScrollOffset(scrollOffset + delta.y() * QApplication::wheelScrollLines() * scrollStep / 120);
	event->accept();
}

void cFFTView::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter painter(this);
	painter.drawImage(0, height() + scrollOffset - spectrumHeight, fftImage);

	QBrush brush(QColor(255, 255, 255, 128));
	painter.setBrush(brush);
	painter.setPen(Qt::NoPen);
	painter.drawRect(
		QRect(QPoint(0, FrequencyToY(highFreq) - 1), QPoint(width(), FrequencyToY(lowFreq) - 1)));

	// frequencies at the top, in the middle and at the bottom of the visible part
	painter.setPen(Qt::red);
	QFont font = QApplication::font();
	font.setPixelSize(10);
	painter.setFont(font);
	painter.drawText(3, 13, QString("%1 Hz").arg(int(YToFrequency(0))));
	painter.drawText(3, height() / 2, QString("%1 Hz").arg(int(YToFrequency(height() / 2))));
	painter.drawText(3, height() - 3, QString("%1 Hz").arg(int(YToFrequency(height()))));
}

void cFFTView::mousePressEvent(QMouseEvent *event)
{
	firstClickedFreqValue = YToFrequency(mouseLocalY(event));
}

void cFFTView::mouseReleaseEvent(QMouseEvent *event)
{
	double secondClickedFreqValue = YToFrequency(mouseLocalY(event));

	emitNewFrequencyBand(firstClickedFreqValue, secondClickedFreqValue);
}

void cFFTView::mouseMoveEvent(QMouseEvent *event)
{
	double secondClickedFreqValue = YToFrequency(mouseLocalY(event));

	emitNewFrequencyBand(firstClickedFreqValue, secondClickedFreqValue);
}

void cFFTView::emitNewFrequencyBand(double freq1, double freq2)
{
	freq1 = qBound(0.0, freq1, double(sampleRate));
	freq2 = qBound(0.0, freq2, double(sampleRate));

	double bandWidth = fabs(freq2 - freq1);
	double midFreq = (freq1 + freq2) * 0.5;

	emit newFrequencySelected(midFreq, bandWidth);
}

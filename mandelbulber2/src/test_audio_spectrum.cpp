/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * test of the spectrum of audio files
 */

#include "test.hpp"

#include <omp.h>

#include <vector>

#include <QByteArray>
#include <QDataStream>
#include <QDir>
#include <QFile>

#include "audio_track.h"
#include "random.hpp"

// spectrum of an audio file, calculated with one and with all threads
void Test::audioSpectrumMaximum() const
{
	if (IsBenchmarking()) return;
#ifdef USE_SNDFILE
	// the maximum of the spectrum doesn't depend on the number of threads
	const int samples = 44100 * 4;
	QByteArray wave;
	QDataStream stream(&wave, QIODevice::WriteOnly);
	stream.setByteOrder(QDataStream::LittleEndian);
	stream.writeRawData("RIFF", 4);
	stream << quint32(36 + samples * 2);
	stream.writeRawData("WAVEfmt ", 8);
	stream << quint32(16) << quint16(1) << quint16(1) << quint32(44100) << quint32(88200)
				 << quint16(2) << quint16(16);
	stream.writeRawData("data", 4);
	stream << quint32(samples * 2);
	cRandom random;
	random.Initialize(1234);
	for (int i = 0; i < samples; i++)
		stream << qint16(random.DoubleRandom(-10000.0, 10000.0));
	const QString fileName = testFolder() + QDir::separator() + "noise.wav";
	QFile file(fileName);
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write(wave);
	file.close();

	cAudioTrack track;
	const auto calculate = [&]()
	{
		track.LoadAudio(fileName);
		track.setFramesPerSecond(30.0);
		track.calculateFFT();
	};

	const int threads = omp_get_max_threads();
	omp_set_num_threads(1);
	calculate();
	omp_set_num_threads(threads);
	QVERIFY(track.isLoaded());
	const float maximum = track.getMaxFft();
	QVERIFY(maximum > 0.0f);
	std::vector<float> bands; // the values are divided by the maximum of every frequency
	for (int i = 0; i < 100; i++)
		bands.push_back(track.getBand(0, 200.0 * (i + 1), 10.0, false));

	int differences = 0;
	for (int repeat = 0; repeat < 50; repeat++)
	{
		calculate();
		bool different = track.getMaxFft() != maximum;
		for (int i = 0; i < 100; i++)
		{
			if (track.getBand(0, 200.0 * (i + 1), 10.0, false) != bands[i]) different = true;
		}
		if (different) differences++;
	}
	QVERIFY2(
		differences == 0, qPrintable(QString("%1 of 50 results are different").arg(differences)));
#endif
}

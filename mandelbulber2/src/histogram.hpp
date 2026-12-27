/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2015-20 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Histogram class
 */

#ifndef MANDELBULBER2_SRC_HISTOGRAM_HPP_
#define MANDELBULBER2_SRC_HISTOGRAM_HPP_

#include <vector>

#include <QMetaType>

class cHistogram
{
public:
	cHistogram();
	cHistogram(int size);
	~cHistogram();
	void Resize(int size);
	void Clear();

	inline void Add(int index)
	{
		if (index >= 0 && index < histSize)
		{
			data[index]++;
			count++;
			sum += index;
		}
		else if (index >= histSize)
		{
			data[histSize]++;
			count++;
			sum += histSize;
		}
	}

	// Adds the amount of samples at once; used to merge per-tile histograms
	// collected on the OpenCL path into the shared render statistics
	inline void AddWeighted(int index, long long amount)
	{
		if (amount <= 0) return;
		if (index >= 0 && index < histSize)
		{
			data[index] += amount;
			count += amount;
			sum += static_cast<long long>(index) * amount;
		}
		else if (index >= histSize)
		{
			data[histSize] += amount;
			count += amount;
			sum += histSize * amount;
		}
	}

	// Adds all samples of another histogram
	void Merge(const cHistogram &other)
	{
		for (int i = 0; i <= other.histSize; i++)
			AddWeighted(i, other.GetHist(i));
	}

	long long GetHist(int index) const;
	long long GetCount() const { return count; }
	long long GetSum() const { return sum; }
	int GetSize() const { return histSize; }

private:
	void Alloc(int size);

	std::vector<long long> data; // long has only 32 bits on Windows
	long long count;
	long long sum;
	int histSize;
};

Q_DECLARE_METATYPE(cHistogram)

#endif /* MANDELBULBER2_SRC_HISTOGRAM_HPP_ */

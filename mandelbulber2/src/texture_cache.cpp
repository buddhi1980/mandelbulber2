/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2024 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * TODO: description
 */

#include "texture_cache.h"

#include "texture.hpp"

std::shared_ptr<cTextureCache> gTextureCache;

cTextureCache::cTextureCache()
{

	cache.setMaxCost(4096 * 1024);
}

cTextureCache::~cTextureCache()
{
	// TODO Auto-generated destructor stub
}

void cTextureCache::Remove(const QString &fileName)
{
	mutex.lock();
	cache.remove(fileName);
	mutex.unlock();
}

void cTextureCache::setMaxSize(size_t _maxSizeKB)
{
	mutex.lock();

	cache.setMaxCost(_maxSizeKB);

	mutex.unlock();
}

void cTextureCache::AddToCache(cTexture *tex)
{
	mutex.lock();
	QString filename = tex->GetFileName();
	if (!cache.contains(filename))
	{
		cTexture *textureCopy = new cTexture(*tex);

		int cost = int(tex->GetMemorySize() / 1024);
		cache.insert(filename, textureCopy, cost);
	}
	mutex.unlock();
}

cTexture *cTextureCache::GetTexture(const QString &requestedFileName)
{
	mutex.lock();
	if (cache.contains(requestedFileName))
	{
		cTexture *outTexture = cache[requestedFileName];
		mutex.unlock();
		return outTexture;
	}
	else
	{
		mutex.unlock();
		return nullptr;
	}
}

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

#include <QDateTime>
#include <QFileInfo>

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

void cTextureCache::setMaxSize(size_t _maxSizeKB)
{
	mutex.lock();

	cache.setMaxCost(_maxSizeKB);

	mutex.unlock();
}

QString cTextureCache::Key(const QString &fileName)
{
	const QFileInfo file(fileName);
	return QString("%1|%2|%3")
		.arg(file.lastModified().toMSecsSinceEpoch())
		.arg(file.size())
		.arg(fileName);
}

void cTextureCache::AddToCache(const QString &key, cTexture *tex)
{
	mutex.lock();
	if (!cache.contains(key))
	{
		cTexture *textureCopy = new cTexture(*tex);

		int cost = int(tex->GetMemorySize() / 1024);
		cache.insert(key, textureCopy, cost);
	}
	mutex.unlock();
}

cTexture *cTextureCache::GetTexture(const QString &key)
{
	mutex.lock();
	if (cache.contains(key))
	{
		cTexture *outTexture = cache[key];
		mutex.unlock();
		return outTexture;
	}
	else
	{
		mutex.unlock();
		return nullptr;
	}
}

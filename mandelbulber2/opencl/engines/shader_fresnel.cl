/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2021 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * calculate Fresnel equations for reflectance and refraction
 */

#ifdef USE_REFRACTION
REAL3 RefractVector(const REAL3 normal, const REAL3 incident, REAL n1, REAL n2)
{
	const REAL n = n1 / n2;
	const REAL cosI = -dot(normal, incident);
	const REAL sinT2 = n * n * (REALC(1.0) - cosI * cosI);
	if (sinT2 > REALC(1.0)) return (REAL3){REALC(0.0), REALC(0.0), REALC(0.0)}; // total internal reflection
	const REAL cosT = sqrt(REALC(1.0) - sinT2);
	return incident * n + normal * (n * cosI - cosT);
}
#endif

#if defined(USE_REFRACTION) || defined(USE_REFLECTANCE) || defined(USE_ENV_MAPPING)
REAL Reflectance(const REAL3 normal, const REAL3 incident, REAL n1, REAL n2)
{
	const REAL n = n1 / n2;
	const REAL cosI = -dot(normal, incident);
	const REAL sinT2 = n * n * (REALC(1.0) - cosI * cosI);
	if (sinT2 > REALC(1.0)) return REALC(1.0); // total internal reflection
	const REAL cosT = sqrt(REALC(1.0) - sinT2);
	const REAL r0rth = (n1 * cosI - n2 * cosT) / (n1 * cosI + n2 * cosT);
	const REAL rPar = (n2 * cosI - n1 * cosT) / (n2 * cosI + n1 * cosT);
	return (r0rth * r0rth + rPar * rPar) / REALC(2.0);
}
#endif
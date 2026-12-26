/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2019 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * calculation of distance from orbit trap for "fake lights"
 */

// FAKE_LIGHTS - common orbit trap lights, FAKE_LIGHTS_PER_MATERIAL - at least one material has its
// own
#if defined(FAKE_LIGHTS) || defined(FAKE_LIGHTS_PER_MATERIAL)
#define ORBIT_TRAP_LIGHTS
#endif

#ifdef ORBIT_TRAP_LIGHTS

float OrbitTrapShapeDistance(float4 z4, int shape, float3 orbitTrap, matrix33 rotation, float size,
	float lineLength, float thickness)
{
	float dist = 0.0f;
	float3 z = z4.xyz;
	float3 delta = z - orbitTrap;

	if (shape != fakeLightsShapePoint) delta = Matrix33MulFloat3(rotation, delta);

	switch (shape)
	{
		case fakeLightsShapeLine:
		{
			// line length 0 means an infinite line, otherwise a segment centered on the trap point
			float dx = 0.0f;
			if (lineLength > 0.0f) dx = max(fabs(delta.x) - 0.5f * lineLength, 0.0f);
			dist = length((float3){dx, delta.y, delta.z});
			break;
		}
		case fakeLightsShapeCircle:
		{
			float lengthYZ = length(delta.yz) - size;
			dist = length((float2){lengthYZ, delta.x});
			break;
		}
		case fakeLightsShapeSquare:
		{
			float dy = max(fabs(fabs(delta.y) - size), fabs(delta.z) - size);
			float dz = max(fabs(fabs(delta.z) - size), fabs(delta.y) - size);
			float deltaRect = min(dy, dz);
			dist = length((float2){deltaRect, delta.x});
			break;
		}
		case fakeLightsShapeSphere:
		{
			float lengthYZ = length(delta.yz) - size;
			float distYZ = length((float2){lengthYZ, delta.x});

			float lengthXZ = length(delta.xz) - size;
			float distXZ = length((float2){lengthXZ, delta.y});

			float lengthXY = length(delta.xy) - size;
			float distXY = length((float2){lengthXY, delta.z});

			dist = min(min(distYZ, distXZ), distXY);
			break;
		}
		case fakeLightsShapeCube:
		{
			float dy_x = max(fabs(fabs(delta.y) - size), fabs(delta.z) - size);
			float dz_x = max(fabs(fabs(delta.z) - size), fabs(delta.y) - size);
			float dx_z = max(fabs(fabs(delta.y) - size), fabs(delta.x) - size);
			float deltaRectYZ = min(dy_x, dz_x);
			float distYZ = length((float2){deltaRectYZ, fabs(fabs(delta.x) - size)});
			float distXZ = length((float2){dx_z, fabs(fabs(z.z) - size)});

			dist = min(distYZ, distXZ);
			break;
		}
		default: // fakeLightsShapePoint
		{
			dist = length(delta);
			break;
		}
	}

	return dist / thickness;
}

#endif // ORBIT_TRAP_LIGHTS

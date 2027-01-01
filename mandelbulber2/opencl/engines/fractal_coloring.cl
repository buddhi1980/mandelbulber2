/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2018-20 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * CalculateColorIndex() function
 */

#ifdef USE_FRACTAL_COLORING

REAL CalculateColorIndex(bool isHybrid, REAL r, REAL4 z, REAL colorMin,
	const sExtendedAuxCl *extendedAux, __global sFractalColoringCl *fractalColoring,
	cl_int coloringFunction, __global sFractalCl *defaultFractal)
{
	REAL colorIndex = REALC(0.0);
	// color by numbers

	if (fractalColoring->extraColorEnabledFalse)
	{
#ifdef USE_EXTRA_COLORING
		REAL colorValue = REALC(0.0);
		// initial color value
		colorValue = fractalColoring->initialColorValue;

		// colorValue initial condition components
		if (fractalColoring->initCondFalse)
		{
			REAL initColorValue = REALC(0.0);
			REAL3 xyzC = (REAL3){extendedAux->c.x, extendedAux->c.y, extendedAux->c.z};
			if (fractalColoring->icRadFalse) initColorValue = length(xyzC) * fractalColoring->icRadWeight;

			if (fractalColoring->icXYZFalse)
			{
				if (fractalColoring->icFabsFalse)
				{
					xyzC = xyzC * fractalColoring->xyzC111;
				}
				else
				{
					xyzC = fabs(xyzC) * fractalColoring->xyzC111;
				}
				initColorValue += xyzC.x + xyzC.y + xyzC.z;
			}
			colorValue += initColorValue;
		}

		// orbit trap component
		if (fractalColoring->orbitTrapTrue)
		{
			colorValue += colorMin * fractalColoring->orbitTrapWeight;
		}
		// auxiliary color components
		if (fractalColoring->auxColorFalse)
		{
			colorValue += extendedAux->color * fractalColoring->auxColorWeight // aux.color
										+ extendedAux->colorHybrid // transf_hybrid_color inputs
												* fractalColoring->auxColorHybridWeight;
		}

		// radius components (historic)
		if (fractalColoring->radFalse)
		{
			REAL rad = r;
			if (fractalColoring->radDiv1e13False) rad /= REALC(1e13);
			if (fractalColoring->radSquaredFalse) rad *= rad;
			colorValue += rad * fractalColoring->radWeight;
		}

		// radius / DE components (historic)
		if (fractalColoring->radDivDeFalse)
		{
			REAL distEst = extendedAux->DE;
			REAL radDE = r;
			if (fractalColoring->radDivDE1e13False) radDE /= REALC(1e13);
			if (fractalColoring->radDivDeSquaredFalse) radDE *= radDE;
			radDE /= distEst;

			colorValue += radDE * fractalColoring->radDivDeWeight;
		}

		REAL addValue = REALC(0.0);
		// XYZ bias (example of a basic input)
		REAL xyzValue = REALC(0.0);
		if (fractalColoring->xyzBiasEnabledFalse)
		{
			REAL3 xyzAxis = (REAL3){z.x, z.y, z.z};
			if (fractalColoring->xyzDiv1e13False) xyzAxis /= REALC(1e13); // mult rounding error ?

			if (fractalColoring->xyzFabsFalse)
			{
				xyzAxis = xyzAxis * fractalColoring->xyz000;
			}
			else
			{
				xyzAxis = fabs(xyzAxis) * fractalColoring->xyz000;
			}
			if (fractalColoring->xyzXSqrdFalse) xyzAxis.x *= xyzAxis.x;
			if (fractalColoring->xyzYSqrdFalse) xyzAxis.y *= xyzAxis.y;
			if (fractalColoring->xyzZSqrdFalse) xyzAxis.z *= xyzAxis.z;

			xyzValue = (xyzAxis.x + xyzAxis.y + xyzAxis.z)
								 * (REALC(1.0) + (fractalColoring->xyzIterScale * extendedAux->i));
		}

		addValue += xyzValue; // addValue accumulates outputs

		colorValue += addValue; // all extra inputs

		// colorValue iteration components
		if (fractalColoring->iterGroupFalse)
		{
			// Iter ADD,  this allows the input to be influenced by iteration number
			if (fractalColoring->iterAddScaleTrue && extendedAux->i > fractalColoring->iStartValue)
			{
				int iUse = extendedAux->i - fractalColoring->iStartValue;
				colorValue += fractalColoring->iterAddScale * iUse;
			}
			// Iter SCALE,
			if (fractalColoring->iterScaleFalse && extendedAux->i >= fractalColoring->iStartValue)
			{
				int iUse = extendedAux->i - fractalColoring->iStartValue;
				colorValue *= (iUse * fractalColoring->iterScale) + REALC(1.0);
			}
		}

		// final colorValue controls
		if (fractalColoring->globalPaletteFalse)
		{
			// // add curve function
			if (fractalColoring->addEnabledFalse)
			{
				if (colorValue > fractalColoring->addStartValue)
				{
					colorValue +=
						(REALC(1.0)
							- REALC(1.0)
									/ (REALC(1.0)
										 + (colorValue - fractalColoring->addStartValue) / fractalColoring->addSpread))
						* fractalColoring->addMax;
				}
			}

			// parabolic function
			if (fractalColoring->parabEnabledFalse)
			{
				if (colorValue > fractalColoring->parabStartValue)
				{
					REAL parab = colorValue - fractalColoring->cosStartValue;
					parab = parab * parab * fractalColoring->parabScale;
					colorValue += parab;
				}
			}

			// trig function
			if (fractalColoring->cosEnabledFalse)
			{
				if (colorValue > fractalColoring->cosStartValue)
				{
					REAL trig = (REALC(0.5)
												 - REALC(0.5)
														 * cos((colorValue - fractalColoring->cosStartValue) * M_PI_F
																	 / (fractalColoring->cosPeriod * REALC(2.0))))
											 * fractalColoring->cosAdd;
					colorValue += trig;
				}
			}

			// round function
			if (fractalColoring->roundEnabledFalse)
			{
				REAL roundScale = fractalColoring->roundScale;
				colorValue /= roundScale;
				colorValue = round(colorValue) * roundScale;
			}
		}

		// palette max min controls
		REAL minCV = fractalColoring->minColorValue;
		REAL maxCV = fractalColoring->maxColorValue;
		if (colorValue < minCV) colorValue = minCV;
		if (colorValue > maxCV) colorValue = maxCV;

		colorIndex = colorValue * REALC(256.0); // convert to colorValue units

#endif
	}

	// Historic HYBRID MODE coloring
	else if (isHybrid)
	{
		// orbit trap
		colorMin = min(REALC(100.0), colorMin);

		// aux.color
		REAL mboxColor = extendedAux->color;
		// REAL mboxColor = min(extendedAux->color, 1000.0);

		// rad/DE
		REAL r2 = min(r / fabs(extendedAux->DE), REALC(20.0));

		// summation
		if (!fractalColoring->extraColorOptionsEnabledFalse)
		{
			colorIndex = (colorMin * REALC(1000.0) + mboxColor * REALC(100.0) + r2 * REALC(5000.0));
		}
		else
		{
			colorIndex = (colorMin * REALC(1000.0) * fractalColoring->hybridOrbitTrapScale1
										+ mboxColor * REALC(100.0) * fractalColoring->hybridAuxColorScale1
										+ r2 * REALC(5000.0) * fractalColoring->hybridRadDivDeScale1);
		}
	}

	// NORMAL MODE Coloring
	else
	{

		switch (coloringFunction)
		{
			case clColoringFunctionABox:
			{
				colorIndex =
					extendedAux->color * REALC(100.0)													 // folds part
					+ r * defaultFractal->mandelbox.color.factorR / REALC(1e13) // abs z part
					+ ((fractalColoring->coloringAlgorithm != fractalColoringCl_Standard) ? colorMin * REALC(1000.0)
																																								: REALC(0.0));
				break;
			}
			case clColoringFunctionIFS: colorIndex = colorMin * REALC(1000.0); break;
			case clColoringFunctionAmazingSurf: colorIndex = colorMin * REALC(200.0); break;
			case clColoringFunctionDonut:
				colorIndex = extendedAux->color * REALC(2000.0) / extendedAux->i;
				break;
			case clColoringFunctionDefault: colorIndex = colorMin * REALC(5000.0); break;
			case clColoringFunctionUndefined: colorIndex = REALC(0.0); break;
		}
	}

	return colorIndex;
}

#endif // USE_FRACTAL_COLORING

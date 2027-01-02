/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2014-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * cRenderWorker class - worker for rendering image on single CPU core
 */

#ifndef MANDELBULBER2_SRC_RENDER_WORKER_HPP_
#define MANDELBULBER2_SRC_RENDER_WORKER_HPP_

#include <memory>

#include <QObject>
#include <QThread>

#include "algebra.hpp"
#include "calculate_distance.hpp"
#include "color_structures.hpp"
#include "statistics.h"
#include "texture_enums.hpp"

// forward declarations
class cMaterial;
class cLight;
class cCameraTarget;
class cImage;
struct sRenderData;
struct sParamRender;
class cHybridFractalSequences;
class cScheduler;

// ambient occlusion data
struct sVectorsAround
{
	CVector3 v;
	sRGBFloat color;
};

class cRenderWorker : public QObject
{
	Q_OBJECT

public:
	struct sThreadData
	{
		int id;
		int startLine;
		std::shared_ptr<cScheduler> scheduler;
	};

	cRenderWorker(std::shared_ptr<const sParamRender> _params,
		std::shared_ptr<const cHybridFractalSequences> _fractal, std::shared_ptr<sThreadData> _threadData,
		std::shared_ptr<sRenderData> _data, std::shared_ptr<cImage> _image);
	~cRenderWorker() override;

	// PrepareAOVectors() is public because is needed also for OpenCL data
	void PrepareAOVectors();
	const sVectorsAround *getAOVectorsAround() const { return AOVectorsAround.data(); }
	int getAoVectorsCount() const { return AOVectorsCount; }

	QThread workerThread;

private:
	// ray-marching step data
	struct sStep
	{
		double distance = 0.0;
		double step = 0.0;
		CVector3 point;
		int iters = 0;
		double distThresh = 0.0;
	};

	struct sRayBuffer
	{
		std::vector<sStep> stepBuff;
		int buffCount = 0;
	};

	struct sRayMarchingIn
	{
		CVector3 start;
		CVector3 direction;
		double minScan = 0.0;
		double maxScan = 0.0;
		bool binaryEnable = false;
		bool invertMode = false;
	};

	struct sRayMarchingInOut
	{
		inline sRayMarchingInOut &operator=(const sRayMarchingInOut &assign) = default;
		sStep *stepBuff;
		int *buffCount;
	};

	struct sRayMarchingOut
	{
		CVector3 point;
		CVector3 transformedPoint;
		double lastDist = 0.0;
		double depth = 0.0;
		double distThresh = 0.0;
		int objectId = 0;
		// -1 means "no fractal sequence identified for this hit" (primitives and rays that
		// resolved nothing). Consumers must check it before using the sequence.
		int seqIndex = -1;
		bool hasTransformedPoint = false;
		bool found = false;
		// for the statistics, in the same way as in the OpenCL engine (sRaymarchStatsCl)
		int steps = 0;		 // steps along the ray and of the binary search
		int hitIters = -1; // iterations at the step where the surface was hit, -1 without a hit
	};

	enum enumRayBranch
	{
		rayBranchReflection,
		rayBranchRefraction,
		rayBranchDone,
	};

	struct sRayRecursionIn
	{
		sRayMarchingIn rayMarchingIn;
		bool calcInside;
		sRGBAFloat resultShader;
		sRGBAFloat objectColour;
		enumRayBranch rayBranch;
	};

	struct sRayRecursionOut
	{
		sRayMarchingOut rayMarchingOut;
		CVector3 point;
		sRGBAFloat resultShader;
		sRGBAFloat objectColour;
		sRGBAFloat specular;
		sRGBAFloat outShadow;
		sRGBFloat outGlobalIllumination;
		sRGBFloat outAmbientOcclusion;
		CVector3 normal;
		float fogOpacity;
		bool found;
	};

	struct sRayRecursionInOut
	{
		sRayMarchingInOut rayMarchingInOut;
	};

	struct sShaderInputData
	{
		CVector3 point;
		CVector3 transformedPoint;
		CVector3 viewVector;
		CVector3 normal;
		double distThresh; // distance threshold depend on 'detailLevel'
		double lastDist;
		double delta; // initial step distance for shaders based on distance form camera
		double depth;
		sStep *stepBuff = nullptr;
		int stepCount = 0;
		// identification of the hit object; seqIndex -1 means that no fractal sequence belongs
		// to the hit (a primitive, or a ray that resolved no object) - shaders must check it
		// before asking for a sequence
		int objectId = -1;
		int seqIndex = -1;
		bool hasTransformedPoint = false;
		bool invertMode = false;
		cMaterial *material = nullptr;
		sRGBFloat texDiffuse;
		sRGBFloat texColor;
		sRGBFloat texLuminosity;
		sRGBFloat texReflectance;
		sRGBFloat texTransparency;
		sRGBFloat texTransparencyAlpha;
		float perlinNoise;

		CVector3 GetFractalPoint() const { return hasTransformedPoint ? transformedPoint : point; }
	};

	struct sRayStack
	{
		sRayRecursionIn in;
		sRayRecursionOut out;
		sRGBAFloat reflectShader;
		sRGBAFloat transparentShader;
		enumRayBranch rayBranch;
		bool goDeeper;
	};

	struct sGradientsCollection
	{
		sRGBFloat surface;
		sRGBFloat specular;
		sRGBFloat diffuse;
		sRGBFloat luminosity;
		sRGBFloat roughness;
		sRGBFloat reflectance;
		sRGBFloat trasparency;
	};

	// functions
	void PrepareMainVectors();
	void PrepareReflectionBuffer();
	void PrepareObjectStack();
	void RayMarching(sRayMarchingIn &in, sRayMarchingInOut *inOut, sRayMarchingOut *out) const;
	// Takes the object identification (objectId / fractal sequence / local point) from a
	// distance query. Queries that resolved no scene object are ignored, so a ray hit keeps
	// the identification of the surface it really hit instead of getting a fractured state
	// (a real objectId combined with a missing fractal sequence).
	void UpdateHitObject(const sDistanceOut &distanceOut, sRayMarchingOut *out) const;
	double CalcDistThresh(CVector3 point) const;
	double CalcDelta(CVector3 point) const;
	static double IterOpacity(
		double step, double iters, double maxN, double trim, double trimHigh, double opacitySp);
	double CloudOpacity(
		CVector3 point, double distance, double detailSize, double *distanceOut) const;
	double DistanceFogOpacity(const double step, double distance, double volFogDistanceFromSurface,
		double volFogDistanceFactor, double volFogDensity, double &distanceShifted) const;
	sRayRecursionOut RayRecursion(sRayRecursionIn in, sRayRecursionInOut &inOut);
	void MonteCarloDOF(CVector3 *startRay, CVector3 *viewVector) const;
	double MonteCarloDOFNoiseEstimation(
		sRGBFloat pixel, int repeat, sRGBFloat pixelSum, sRGBFloat &StdDevSum);

	// shaders
	sRGBAFloat ObjectShader(const sShaderInputData &input, sRGBAFloat *surfaceColour,
		sRGBAFloat *specularOut, sRGBFloat *iridescence, sRGBAFloat *outShadow,
		sRGBFloat *outAmbientOcclusion, sRGBFloat *luminosityEmissiveOut,
		sGradientsCollection *gradients) const;
	CVector3 CalculateNormals(const sShaderInputData &input) const;
	sRGBAFloat SpecularHighlight(const sShaderInputData &input, CVector3 lightVector,
		float specularWidth, float roughness, sRGBFloat diffuseGradient) const;
	sRGBAFloat SpecularHighlightCombined(const sShaderInputData &input, CVector3 lightVector,
		sRGBAFloat surfaceColor, sRGBFloat diffuseGradient) const;
	sRGBAFloat SurfaceColour(
		CVector3 point, const sShaderInputData &input, sGradientsCollection *gradients) const;
	sRGBAFloat FastAmbientOcclusion(const sShaderInputData &input) const;
	sRGBAFloat AmbientOcclusion(const sShaderInputData &input) const;
	sRGBAFloat EnvMapping(const sShaderInputData &input) const;
	sRGBAFloat AuxLightsShader(sShaderInputData &input, sRGBAFloat surfaceColor,
		sGradientsCollection *gradients, sRGBAFloat *specularOut, sRGBAFloat *outShadow) const;
	sRGBAFloat AuxShadow(
		sShaderInputData &input, const cLight *light, double distance, CVector3 lightVector) const;
	sRGBAFloat LightShading(sShaderInputData &input, sRGBAFloat surfaceColor, const cLight *light,
		sGradientsCollection *gradients, sRGBAFloat *outSpecular, sRGBAFloat *outShadow) const;
	sRGBAFloat BackgroundShader(const sShaderInputData &input) const;
	sRGBAFloat FakeLights(
		const sShaderInputData &input, sRGBAFloat surfaceColor, sRGBAFloat *fakeSpec) const;
	sRGBAFloat VolumetricShader(
		const sShaderInputData &input, sRGBAFloat oldPixel, sRGBAFloat *opacityOut) const;

	sRGBFloat TextureShader(
		const sShaderInputData &input, texture::enumTextureSelection texSelect, cMaterial *mat) const;
	CVector3 NormalMapShader(const sShaderInputData &input) const;
	float RoughnessTexture(const sShaderInputData &input) const;
	sRGBFloat IridescenceShader(const sShaderInputData &input) const;
	sRGBFloat GlobalIlumination(
		const sShaderInputData &input, sRGBAFloat objectColor, bool volumetricMode) const;
	void RayleighScattering(const CVector3 &lightVectorTemp, const sShaderInputData &input,
		sRGBFloat &raleighScatteringRGB, sRGBFloat &mieScatteringRGB) const;
	void PerlinNoiseForShaders(sShaderInputData *shaderInputData, const CVector3 &point) const;
	void PerlinNoiseForReflectance(
		const sShaderInputData &shaderInputData, sRGBFloat &reflectDiffused);
	void PerlinNoiseForTransparency(
		const sShaderInputData &shaderInputData, sRGBAFloat &transparency, bool volumeMode);

	// data got from main thread
	const sParamRender *params;
	const cHybridFractalSequences *fractal;
	sRenderData *data;
	std::shared_ptr<sThreadData> threadData;
	std::shared_ptr<cImage> image;

	// internal variables
	int maxRaymarchingSteps;
	CRotationMatrix mRot;
	CRotationMatrix mRotInv;
	CVector3 baseX;
	CVector3 baseY;
	CVector3 baseZ;
	CVector3 viewAngle;
	// CVector3 shadowVector;
	float actualHue;
	int AOVectorsCount;
	int reflectionsMax;
	// Counters of this thread only. They are added to data->statistics after every line, because
	// the common counters can't be changed by many threads at the same time.
	mutable cStatistics workerStatistics;
	bool stopRequest;

	// allocated objects
	std::unique_ptr<cCameraTarget> cameraTarget;
	std::vector<sRayBuffer> rayBuffer;
	std::vector<sRayStack> rayStack;
	std::vector<sVectorsAround> AOVectorsAround;
	// Per-thread scratch buffer used as traversal stack by
	// CalculateDistanceFromObjectsTree. Sized in PrepareObjectStack() to
	// match the scene object tree nesting depth. Mutable because it is
	// passed from const shading/ray-marching methods as working memory.
	mutable std::vector<ObjectTreeStackFrame> objectStack;

public slots:
	void doWork();

signals:
	void finished();
	void error(const QString &result);
};

#endif /* MANDELBULBER2_SRC_RENDER_WORKER_HPP_ */

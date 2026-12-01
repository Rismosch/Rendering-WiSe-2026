/*
This file is part of Nori, a simple educational ray tracer

Copyright (c) 2012 by Wenzel Jakob and Steve Marschner.
*/

#include <nori/integrator.h>
#include <nori/sampler.h>
#include <nori/scene.h>
#include <nori/emitter.h>
#include <nori/bsdf.h>

NORI_NAMESPACE_BEGIN

/**
 * \brief MiPathIntegrator
 */
class MIPathIntegrator : public Integrator {
public:
    MIPathIntegrator(const PropertyList &propList) {
        m_maxBounces = propList.getInteger("maxBounces", 10);
        m_rrMinBounces = propList.getInteger("rrMinBounces", m_maxBounces);
    }

    Color3f Li(const Scene *scene, Sampler *sampler,
                const Ray3f &cameraRay) const {

        Ray3f ray = cameraRay;
        Color3f radiance(0.0f);
        Color3f throughput(1.0f);

        // Information about the previous BSDF sample, for MIS
        float previousBSDFPdf = 0.0f;
        bool previousWasDelta = true;
        Point3f previousPosition;

        for (int i = 0; i < m_maxBounces; ++i) {

            Intersection its;
            if (!scene->rayIntersect(ray, its)) {
                // Environment contribution
                const Emitter* env = scene->getEnvironmentMap();
                if (env)
                    radiance += throughput * env->eval(-ray.d);

                break;
            }

            auto bsdf = its.mesh->getBSDF();

            // 1. Evaluate emission if we hit an emitter
            const Emitter* surfaceEmitter = its.mesh->getEmitter();

            if (surfaceEmitter) {
                float emissionWeight = 1.0f;

                // If we arrived here through a non-delta BSDF sample,
                // compare its PDF against the emitter sampling PDF.
                if (i > 0 && !previousWasDelta) {

                    Vector3f displacement =
                        previousPosition - its.p;

                    float distance = displacement.norm();
                    Vector3f ws_wi = displacement / distance;

                    EmitterQueryRecord eRec(
                        previousPosition,
                        its.p,
                        distance,
                        ws_wi,
                        its.toLocal(ws_wi),
                        ESolidAngle,
                        surfaceEmitter->idx
                    );

                    float pLight = scene->pdfEmitterDirect(eRec);

                    emissionWeight =
                        balanceHeuristic(previousBSDFPdf, pLight);
                }

                radiance += throughput * emissionWeight *
                    surfaceEmitter->eval(its.toLocal(-ray.d));
            }

            // 2. Next-event estimation (sample a light)
            EmitterQueryRecord eRec(its.p);

            Color3f emittedRadianceLight =
                scene->sampleEmitterDirect(eRec, sampler->next2D());

            float weightLight = 0.0f;

            if (emittedRadianceLight.getLuminance() > 0.0f) {

                float cosineEmitter =
                    Frame::cosTheta(its.toLocal(-eRec.ws_wi));

                Ray3f shadowRay(
                    its.p,
                    -eRec.ws_wi,
                    Epsilon,
                    eRec.distance * (1 - Epsilon)
                );

                if (cosineEmitter > 0.0f &&
                    !scene->rayIntersect(shadowRay)) {

                    BSDFQueryRecord bRec(
                        its.toLocal(-ray.d),
                        its.toLocal(-eRec.ws_wi),
                        ESolidAngle,
                        its.uv
                    );

                    float pBSDF = 0.0f;
                    float pLight = 0.0f;

                    if (eRec.measure != EDiscrete) {
                        pBSDF = bsdf->pdf(bRec);
                        pLight = scene->pdfEmitterDirect(eRec);

                        if (pLight + pBSDF > 0.0f)
                            weightLight = balanceHeuristic(pLight, pBSDF);
                    } else {
                        weightLight = 1.0f;
                    }

                    emittedRadianceLight *=
                        bsdf->eval(bRec) * cosineEmitter;

                    radiance += throughput * weightLight *
                        emittedRadianceLight;
                }
            }

            // 3. Sample the BSDF to continue the path
            BSDFQueryRecord bRecSample(
                its.toLocal(-ray.d), its.uv
            );

            Color3f bsdfWeight =
                bsdf->sample(bRecSample, sampler->next2D());

            if (bsdfWeight.isZero())
                break;

            // Store information for MIS when the next ray hits an emitter
            previousPosition = its.p;
            previousWasDelta = (bRecSample.measure == EDiscrete);
            previousBSDFPdf = previousWasDelta
                ? 0.0f
                : bsdf->pdf(bRecSample);

            // Update throughput for the continuation path
            throughput *= bsdfWeight;

            // 4. Russian roulette
            if (i >= m_rrMinBounces) {

                float p = std::min(0.95f, throughput.maxCoeff());

                if (p <= 0.0f || sampler->next1D() > p)
                    break;

                throughput /= p;
            }

            // 5. Spawn the next ray
            Vector3f worldDirection = its.toWorld(bRecSample.wo);
            worldDirection.normalize();

            ray = Ray3f(its.p, worldDirection);
        }

        return radiance;
    }

    std::string toString() const {
        std::ostringstream oss;
        oss << "MIPathIntegrator[" << endl
            << " maxBounces = " << m_maxBounces << endl
            << " rrMinBounces = " << m_rrMinBounces << endl
            << "]";
        return oss.str();
    }

private:
    float balanceHeuristic(float p1, float p2) const {
        float denominator = p1 + p2;

        return denominator > 0.0f
            ? p1 / denominator
            : 0.0f;
    }

    int m_maxBounces;
    int m_rrMinBounces;
};

NORI_REGISTER_CLASS(MIPathIntegrator, "mipath");
NORI_NAMESPACE_END

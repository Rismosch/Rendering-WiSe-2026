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
* \brief DirectLightIntegrator
*/
class MIPathIntegrator : public Integrator {
public:
    MIPathIntegrator(const PropertyList &propList) {
        m_maxBounces = propList.getInteger("maxBounces", 10);
        m_rrMinBounces = propList.getInteger("rrMinBounces", m_maxBounces);
    }

    Color3f Li(const Scene *scene, Sampler *sampler,
               const Ray3f &cameraRay) const {
        // cached values between bounces
        Ray3f ray = cameraRay;
        Color3f radiance {0.0f};
        Color3f throughput {1.0f};

        // iterate bounces
        for (int i = 0; i < m_maxBounces; ++i) {
            // 1. check if we hit something
            Intersection its;
            if (!scene->rayIntersect(ray, its)) {
                // nothing hit! evaluate environment and stop bouncing
                auto emitter = scene->getEnvironmentMap();
                if (emitter) {
                    radiance += throughput * emitter->eval(-ray.d);
                }

                break;
            }


            // Sample emitter
            EmitterQueryRecord eRec(its.p);
            Color3f emittedRadianceLight = scene->sampleEmitterDirect(
                eRec,
                sampler->next2D()
            );

            auto bsdf = its.mesh->getBSDF();

            // evaluated only if direction sampled from Emitter hits an actual emitter
            float pLightBSDF = 0.0f;
            float pLightEmitter = 0.0f;

            // check validity before accessing eRec
            bool lightHitsEmitter = false;
            if (emittedRadianceLight.getLuminance() > 0.0f) {

                const float cosineEmitter =
                    Frame::cosTheta(its.toLocal(-eRec.ws_wi));

                const Ray3f shadowRay(
                    its.p, -eRec.ws_wi,
                    Epsilon, eRec.distance * (1 - Epsilon)
                );

                if (cosineEmitter > 0.0f && !scene->rayIntersect(shadowRay)) {
                    BSDFQueryRecord bRec(
                        its.toLocal(-ray.d),
                        its.toLocal(-eRec.ws_wi),
                        ESolidAngle,
                        its.uv
                    );

                    // only evaluate PDFs for continuous samples
                    if (eRec.measure != EDiscrete) {
                        pLightBSDF = bsdf->pdf(bRec);
                        pLightEmitter = scene->pdfEmitterDirect(eRec);
                    }

                    emittedRadianceLight *=
                        bsdf->eval(bRec) * cosineEmitter;

                    lightHitsEmitter = true;
                }
            }

            // Sample BSDF
            BSDFQueryRecord bRecSample(
                its.toLocal(-ray.d), its.uv
            );

            Color3f emittedRadianceBSDF = bsdf->sample(
                bRecSample, sampler->next2D()
            );

            // evaluated only if direction sampled from BSDF hits an emitter
            float pBSDFBSDF = 0.0f;
            float pBSDFLight = 0.0f;

            // check validity before accessing bRecSample
            bool bsdfHitsEmitter = false;
            if (emittedRadianceBSDF.getLuminance() > 0.0f) {

                const Ray3f bsdfRay(
                    its.p, its.toWorld(bRecSample.wo)
                );

                Intersection BSDFIts;
                if (scene->rayIntersect(bsdfRay, BSDFIts)) {

                    const Emitter* emitter = BSDFIts.mesh->getEmitter();

                    if (emitter) {
                        bsdfHitsEmitter = true;

                        // The direction in which emitter emits light
                        Vector3f displacement = its.p - BSDFIts.p;
                        float distance = displacement.norm();
                        Vector3f ws_wi = displacement / distance;

                        // Only evaluate PDFs for continuous samples
                        if (bRecSample.measure != EDiscrete) {

                            pBSDFBSDF =
                                its.mesh->getBSDF()->pdf(bRecSample);

                            EmitterQueryRecord eRecBSDF(
                                its.p,
                                BSDFIts.p,
                                distance,
                                ws_wi,
                                BSDFIts.toLocal(ws_wi),
                                ESolidAngle,
                                emitter->idx
                            );

                            pBSDFLight = scene->pdfEmitterDirect(eRecBSDF);
                        }

                        emittedRadianceBSDF *=
                            emitter->eval(BSDFIts.toLocal(ws_wi));
                    }
                }
            }

            float weightLight = 0.0f;
            float weightBSDF = 0.0f;

            if (lightHitsEmitter) {
                if (eRec.measure == EDiscrete) {
                    weightLight = 1.0f;
                } else if (pLightEmitter + pLightBSDF > 0.0f) {
                    weightLight =
                        balanceHeuristic(pLightEmitter, pLightBSDF);
                }
            }

            if (bsdfHitsEmitter) {
                if (bRecSample.measure == EDiscrete) {
                    weightBSDF = 1.0f;
                } else if (pBSDFBSDF + pBSDFLight > 0.0f) {
                    weightBSDF =
                        balanceHeuristic(pBSDFBSDF, pBSDFLight);
                }
            }

            radiance += throughput * weightLight * emittedRadianceLight;
            radiance += throughput * weightBSDF * emittedRadianceBSDF;

            //const Emitter* emitter = its.mesh->getEmitter();
            //if (emitter) {
            //    radiance += throughput * emitter->eval(its.toLocal(-ray.d));
            //}

            throughput *= emittedRadianceBSDF;

            // russian roulette!
            if (i >= m_rrMinBounces) {
                float p = std::min(0.95f, throughput.maxCoeff());
                if (p <= 0.0f || sampler->next1D() > p) {
                    break;
                }

                throughput /= p;
            }



            // compute new ray
            auto worldDirection = its.toWorld(bRecSample.wo);
            worldDirection.normalize();
            ray = Ray3f{its.p, worldDirection};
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
    float uniformHeuristic(float p1, float p2) const {
        if (p1 <= 0.0f)
            return 0.0f;

        return 1.0f / (1 + (p2 > 0.0f));
    }

    float balanceHeuristic(float p1, float p2) const {
        float denominator = p1 + p2;

        return denominator > 0.0f
            ? p1 / denominator
            : 0.0f;
    }

    float powerHeuristic(float p1, float p2) const {
        float denominator = p1 * p1 + p2 * p2;

        return denominator > 0.0f
            ? p1 * p1 / denominator
            : 0.0f;
    }

    int m_maxBounces;
    int m_rrMinBounces;
};

NORI_REGISTER_CLASS(MIPathIntegrator, "mipath");
NORI_NAMESPACE_END

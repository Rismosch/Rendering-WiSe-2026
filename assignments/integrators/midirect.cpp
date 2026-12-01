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
class MIDirectLightIntegrator : public Integrator {
public:
    MIDirectLightIntegrator(const PropertyList &propList) {

    }

    Color3f Li(const Scene *scene, Sampler *sampler,
               const Ray3f &ray) const {

        Intersection its;
        if (!scene->rayIntersect(ray, its)) {
            const Emitter* emitter = scene->getEnvironmentMap();
            if (emitter)
                return emitter->eval(-ray.d);
            return {0.0f};
        }

        Color3f Li{0.0f};

        EmitterQueryRecord eRec(its.p);

        // Sample emitter
        Color3f emittedRadianceLight =
            scene->sampleEmitterDirect(eRec, sampler->next2D());

        bool lightHitsEmitter = false;

        // evaluated only if direction sampled from Emitter hits an actual emitter
        float pLightEmitter = 0.0f;
        float pLightBSDF = 0.0f;

        // check validity before accessing eRec
        if (emittedRadianceLight.getLuminance() > 0.0f) {

            const float cosineEmitter =
                Frame::cosTheta(its.toLocal(-eRec.ws_wi));

            const Ray3f shadowRay(
                its.p, -eRec.ws_wi,
                Epsilon, eRec.distance * (1 - Epsilon)
            );

            if (cosineEmitter > 0.0f &&
                !scene->rayIntersect(shadowRay)) {

                BSDFQueryRecord bRec(
                    its.toLocal(-ray.d),
                    its.toLocal(-eRec.ws_wi),
                    ESolidAngle,
                    its.uv
                );

                // only evaluate PDFs for continuous samples
                if (eRec.measure != EDiscrete) {
                    pLightBSDF = its.mesh->getBSDF()->pdf(bRec);
                    pLightEmitter = scene->pdfEmitterDirect(eRec);
                }

                emittedRadianceLight *=
                    its.mesh->getBSDF()->eval(bRec) * cosineEmitter;

                lightHitsEmitter = true;
            }
        }

        // Sample BSDF
        BSDFQueryRecord bRecSample(
            its.toLocal(-ray.d), its.uv
        );

        Color3f emittedRadianceBSDF =
            its.mesh->getBSDF()->sample(
                bRecSample, sampler->next2D()
            );

        bool bsdfHitsEmitter = false;

        // evaluated only if direction sampled from BSDF hits an emitter
        float pBSDFLight = 0.0f;
        float pBSDFBSDF = 0.0f;

        Intersection BSDFIts;

        // check validity before accessing bRecSample
        if (emittedRadianceBSDF.getLuminance() > 0.0f) {

            const Ray3f bsdfRay(
                its.p, its.toWorld(bRecSample.wo)
            );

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

        Li += weightLight * emittedRadianceLight;
        Li += weightBSDF * emittedRadianceBSDF;

        const Emitter* emitter = its.mesh->getEmitter();
        if (emitter)
            Li += emitter->eval(its.toLocal(-ray.d));

        return Li;
    }

    std::string toString() const {
        std::ostringstream oss;
        oss << "MIDirectLightIntegrator[" << endl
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
};

NORI_REGISTER_CLASS(MIDirectLightIntegrator, "midirect");
NORI_NAMESPACE_END

/*
    This file is part of Nori, a simple educational ray tracer

    Copyright (c) 2015 by Wenzel Jakob
*/

#include <nori/integrator.h>
#include <nori/sampler.h>
#include <nori/emitter.h>
#include <nori/bsdf.h>
#include <nori/scene.h>
#include <nori/photon.h>

#include <fstream>

NORI_NAMESPACE_BEGIN

class PhotonMapper : public Integrator {
public:
    /// Photon map data structure
    typedef PointKDTree<Photon> PhotonMap;

    PhotonMapper(const PropertyList &props) {
        /* Lookup parameters */
        m_photonCount  = props.getInteger("photonCount", 1000000);
        m_photonRadius = props.getFloat("photonRadius", 0.0f /* Default: automatic */);

        // path tracing parameters
        m_maxBounces   = props.getInteger("maxBounces", 10);
        m_rrMinBounces = props.getInteger("rrMinBounces", 3);
        m_normalizingFactor = 1.0f;
    }

    void preprocess(const Scene *scene) override {
        int numPhotonsStored = 0;

        /* Create a sample generator for the preprocess step */
        std::unique_ptr<Sampler> sampler =
                std::unique_ptr<Sampler>(static_cast<Sampler*>(NoriObjectFactory::createInstance("independent", PropertyList())));

        /* Reserve memory for the photon map */
        m_photonMap.reserve(m_photonCount+m_photonCount/8); // allow for some overshoot

        /* Estimate a default photon radius */
        if (m_photonRadius == 0.0f)
            m_photonRadius = scene->getBoundingBox().getExtents().norm() / 500.0f;


        // Trace bounc from point to point and at intersection store
        while (numPhotonsStored < m_photonCount){
            Ray3f ray;
            Color3f radiance = scene->sampleEmitterPhoton(ray, sampler.get());
            Color3f throughput {1.0f};
            // Keep track of how many paths we have sampled.
            // We will use this as a normalizer
            m_normalizingFactor += 1.0f ;
            // iterate bounces
            for (int i = 0; i < m_maxBounces; ++i) {
                Intersection its;
                if (!scene->rayIntersect(ray, its)) continue;
                
                auto wi = its.toLocal(-ray.d);

                if (its.mesh->getBSDF()->isDiffuse()){
                    m_photonMap.push_back(Photon(
                        its.p, 
                        wi,
                        radiance * throughput
                    ));
                    numPhotonsStored += 1;
                }

                // Evaluate BSDF and update throughput
                BSDFQueryRecord bRec(wi, its.uv);
                auto bsdf = its.mesh->getBSDF()->sample(bRec, sampler->next2D());
                throughput *= bsdf;
                
                // Inside the bounce loop, after updating throughput:
                if (i + 1 >= m_rrMinBounces) {
                    float q = std::min(0.95f, throughput.maxCoeff());
                    if (sampler->next1D() > q)break;              
                    throughput /= q;     
                }

                auto worldDirection = its.toWorld(bRec.wo);
                worldDirection.normalize();
                ray = Ray3f{its.p, worldDirection};

            }

        }
        /* Build the photon map */
        m_photonMap.build();

    }

    Color3f Li(const Scene *scene, Sampler *sampler, const Ray3f &cameraRay) const override {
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

            // 2. if emitter, evaluate and add to radiance
            auto emitter = its.mesh->getEmitter();
            if (emitter) {
                radiance += throughput * emitter->eval(its.toLocal(-ray.d));
            }

             // 2.5. if we hit a diffuse surface, evaluate photon map and return
            if (its.mesh->getBSDF()->isDiffuse()) {
                /* Now let's do a lookup to see if it worked */
                std::vector<uint32_t> results;
                m_photonMap.search(its.p, m_photonRadius, results);
                for (uint32_t i : results) {
                    const Photon &photon = m_photonMap[i];
                    BSDFQueryRecord bRecPhoton(its.toLocal(-ray.d), photon.getDirection(), ESolidAngle, its.uv);
                    radiance += photon.getPower() *its.mesh->getBSDF()->eval(bRecPhoton) / (m_normalizingFactor * M_PI * m_photonRadius * m_photonRadius); 
                }
                break;
            }

            // 3. compute wi
            auto wi = its.toLocal(-ray.d);

            BSDFQueryRecord bRec(wi, its.uv);

            // 4. sample wo and value from bsdf sampler
            auto bsdf = its.mesh->getBSDF()->sample(bRec, sampler->next2D());

            throughput *= bsdf;


            // 5. compute new ray
            auto worldDirection = its.toWorld(bRec.wo);
            worldDirection.normalize();
            ray = Ray3f{its.p, worldDirection};
        }

        return radiance;
    }

    std::string toString() const override {
        return tfm::format(
            "PhotonMapper[\n"
            "  photonCount = %i,\n"
            "  photonRadius = %f\n"
            "]",
            m_photonCount,
            m_photonRadius
        );
    }
private:

    int m_maxBounces;
    int m_rrMinBounces;

    int m_photonCount;
    float m_photonRadius;
    float m_normalizingFactor;
    PhotonMap m_photonMap;
};

NORI_REGISTER_CLASS(PhotonMapper, "photonmapper");
NORI_NAMESPACE_END

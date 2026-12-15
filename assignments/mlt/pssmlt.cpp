#include <nori/scene.h>
#include <nori/camera.h>
#include <nori/rfilter.h>
#include <nori/bitmap.h>
#include <nori/sampler.h>
#include <nori/integrator.h>
#include <nori/mlt.h>

NORI_NAMESPACE_BEGIN

/// Perturb the sample value using a box mutation
void PSSMLT::boxPerturbation(Sampler *sampler, float &value) {
    const float v = value;
    const float s = 1.0f / 64.0f;
    const float xi = sampler->next1D();
    const float dv = 2.0f * s * (xi - 0.5f);
    float v_ = v + dv;

    if (v_ < 0.0f) {
        v_ += 1.0f;
    }

    if (v >= 1.0) {
        v_ -= 1.0;
    }

    value = v_;
}

/// Perturb the sample value using a smooth mutation
void PSSMLT::smoothPerturbation(Sampler *sampler, float &value) {
    const float v = value;

    const float xi1 = sampler->next1D();
    const float xi2 = sampler->next1D();

    const float s1 = 1.0 / 1024.0;
    const float s2 = 1.0 / 64.0;
    const float dv = s2 * std::exp(-std::log(s2 / s1) * xi1);

    float v_;
    if (xi2 < 0.5f){
        v_ = v + dv;
    }
    else {
        v_ = v - dv;
    }

    if (v_ < 0.0f) {
        v_ += 1.0f;
    }

    if (v_ >= 1.0f) {
        v_ -= 1.0f;
    }

    value = v_;
}

/// Process the Markov Chain. Mutate for \param chainlength steps
void PSSMLT::processMarkovChain(const Scene* scene, Integrator* integrator, Sampler* sampler, HistogramImage &histogram) {
    const Point2i outputSize = scene->getCamera()->getOutputSize();

    /// Current and tentative MCMC states
    ReplaySampler currentState(sampler), tentativeState(sampler);
    Color3f currentContribution, tentativeContribution;

    currentContribution = newChain(scene, integrator, currentState);

    for (int i = 0; i < m_chainlength; ++i) {
        if (sampler->next1D() < m_newChain) {
            tentativeContribution = newChain(scene, integrator, tentativeState);
        } else {
            //tentativeContribution = perturbChainBox(scene, integrator, tentativeState);
            tentativeContribution = perturbChainSmooth(scene, integrator, tentativeState);
        }

        auto c = currentContribution;
        auto t = tentativeContribution;

        const float a = std::min(1.0f, t.mean() / c.mean());

        if (sampler->next1D() < a) {
            currentState.copySamples(tentativeState);
            currentContribution = tentativeContribution;
        }

        auto tent_sample = currentState.getPixelSample();
        auto curr_sample = currentState.getPixelSample();

        Point2f tent_pixel = {
            tent_sample.x() * outputSize.x(),
            tent_sample.y() * outputSize.y(),
        };
        Point2f curr_pixel = {
            curr_sample.x() * outputSize.x(),
            curr_sample.y() * outputSize.y(),
        };

        //histogram.put(curr_pixel, 1);
        if (t.mean() > 0.0f) {
            histogram.put(tent_pixel, a * t / t.mean());
        }

        if (c.mean() > 0.0f) {
            histogram.put(curr_pixel, (1.0f - a) * c / c.mean());
        }

        tentativeState.copySamples(currentState);
    }
}

/// Compute the contribution of a given Markov Chain state
Color3f PSSMLT::computeContribution(const Scene *scene, Integrator *integrator, ReplaySampler &state) const {
    //return testpattern(state.getPixelSample());
    const Camera* camera = scene->getCamera();
    auto samplePosition = state.getPixelSample();
    const Point2i outputSize = camera->getOutputSize();

    Point2f pixelSample = {
        samplePosition.x() * outputSize.x(),
        samplePosition.y() * outputSize.y(),
    };
    auto aperatureSample = state.getApertureSample();

    Ray3f ray;
    Color3f value = camera->sampleRay(ray, pixelSample, aperatureSample);
    value *= integrator->Li(scene, &state, ray);

    //std::cout << integrator->toString() << std::endl;
    return value;
}

NORI_NAMESPACE_END

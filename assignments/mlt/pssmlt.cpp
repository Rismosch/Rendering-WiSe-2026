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
    const float s = 1.0f / 60.0f;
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
    // Exercise 8.3: Implement the smooth perturbation
    throw NoriException("PSSMLT::smoothPerturbation() is not yet implemented!");
}

/// Process the Markov Chain. Mutate for \param chainlength steps
void PSSMLT::processMarkovChain(const Scene* scene, Integrator* integrator, Sampler* sampler, HistogramImage &histogram) {
    const Point2i outputSize = scene->getCamera()->getOutputSize();

    /// Current and tentative MCMC states
    ReplaySampler currentState(sampler), tentativeState(sampler);
    Color3f currentContribution, tentativeContribution;

    currentContribution = newChain(scene, integrator, currentState);

    for (int i = 0; i < m_chainlength; ++i) {
        tentativeContribution = perturbChainBox(scene, integrator, tentativeState);

        // add sample
        auto curr_contrib = currentContribution.mean();
        auto tent_contrib = tentativeContribution.mean();
        //auto curr_contrib = currentContribution.getLuminance();
        //auto tent_contrib = tentativeContribution.getLuminance();

        const float a = std::min(
            1.0f,
            tent_contrib / curr_contrib
        );

        if (sampler->next1D() < a) {
            currentState.copySamples(tentativeState);
            currentContribution = tentativeContribution;
        }

        auto sample = currentState.getPixelSample();

        Point2f pixel = {
            sample.x() * outputSize.x(),
            sample.y() * outputSize.y(),
        };

        histogram.put(pixel, 1);


        //const float a = std::min(
        //    1.0f,
        //    tent_contrib / curr_contrib
        //);
        //const float b = estimateMeanBrightness(scene, integrator, sampler);
        //const float w_tent = b * a;
        //const float w_curr = b * (1.0 - a);

        //auto curr_sample = currentState.getPixelSample();
        //auto tent_sample = tentativeState.getPixelSample();

        //Point2f curr_pixel = {
        //    curr_sample.x() * outputSize.x(),
        //    curr_sample.y() * outputSize.y(),
        //};
        //Point2f tent_pixel = {
        //    tent_sample.x() * outputSize.x(),
        //    tent_sample.y() * outputSize.y(),
        //};
        //Color3f curr_color = currentContribution;
        //Color3f tent_color = tentativeContribution;

        ////histogram.put(tent_pixel, w_tent * tent_color / tent_contrib);
        ////histogram.put(curr_pixel, w_curr * curr_color / curr_contrib);
        //histogram.put(tent_pixel, w_tent * tent_color);
        //histogram.put(curr_pixel, w_curr * curr_color);

        //if (sampler->next1D() < a) {
        //    currentState.copySamples(tentativeState);
        //}
    }
}

/// Compute the contribution of a given Markov Chain state
Color3f PSSMLT::computeContribution(const Scene *scene, Integrator *integrator, ReplaySampler &state) const {
    //TODO: Exercise 8.4: Implement PSSMLT

    // return the testpattern
    return testpattern(state.getPixelSample());
}

NORI_NAMESPACE_END

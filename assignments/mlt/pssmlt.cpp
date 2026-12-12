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
    // Exercise 8.2: Implement the box perturbation
    throw NoriException("PSSMLT::boxPerturbation() is not yet implemented!");
}

/// Perturb the sample value using a smooth mutation
void PSSMLT::smoothPerturbation(Sampler *sampler, float &value) {
    // Exercise 8.3: Implement the smooth perturbation
    float u = sampler->next1D(); //Uniform [0,1)
    float v_ = 0.0f, s1 = 1.0/1024.0, s2 = 1.0/64.0;
    float delta_v = s2*exp(-log(s2/s1)*u);

    if (u < 0.5f){v_ = value + delta_v;}
    else {v_ = value - delta_v;}

    if (v_ < 0.0f){v_ += 1.0f;}
    else if (v_ > 1.0f){v_ -= 1.0f;}
    //throw NoriException("PSSMLT::smoothPerturbation() is not yet implemented!");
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

        auto curr_contrib = currentContribution.mean();
        auto tent_contrib = tentativeContribution.mean();

        const float a = std::min(
            1.0f,
            tent_contrib / curr_contrib
        );        

        if (sampler->next1D() < a) {
            currentState.copySamples(tentativeState);
            currentContribution = tentativeContribution;
        }
        
        auto curr_sample = currentState.getPixelSample();

        Point2f curr_pixel = {
            curr_sample.x() * outputSize.x(),
            curr_sample.y() * outputSize.y(),
        };

        histogram.put(curr_pixel, 1);

        tentativeState.copySamples(currentState);
    }
}

/// Compute the contribution of a given Markov Chain state
Color3f PSSMLT::computeContribution(const Scene *scene, Integrator *integrator, ReplaySampler &state) const {
    //TODO: Exercise 8.4: Implement PSSMLT

    // return the testpattern
    return testpattern(state.getPixelSample());
}

NORI_NAMESPACE_END

#ifndef GEAWIS_STATS_H
#define GEAWIS_STATS_H

#include "geawis.h"

struct Stats{
  pt2_t sum;
  pt_t average;
  pt_t maxval;
  pt_t minval;
  pt_t range;
  pt_t variance;
};

void geawis_stats(Particle_T in_particles[NPARTICLES], Stats &stats);

#endif

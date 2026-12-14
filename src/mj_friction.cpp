/** Please refer to the paper Reliable chattering-free simulation of friction
torque in joints presenting high stiction by Rafael Cisneros */

#include "mj_friction.h"
#include "LambertW/LambertW.h"

#include "LookUpTable/LookUpTable.h"
#include <cmath>
#include <iostream>
#include <memory>

namespace mc_mujoco
{

void updateDerivedParams(JointValSet & set)
{
  set.Tsc = set.Ts - set.Tc;
  set.Z = 1.0 / (set.Kf * set.dt + set.Bf);
  set.den = 1.0 + set.Z * set.Tv;
  set.min = set.Z * set.Ts;
  if(set.Tsc > 0.0 && set.wbrk > 0.0)
  {
    set.max = set.Z * set.Tc - set.wbrk * set.den * std::log(-set.wbrk / set.Z * set.den / set.Tsc * set.lambArg_th);
  }
  else
  {
    set.max = set.min;
  }
}

double setFrictionForces(JointValSet & set)
{
  double w = set.velocity;

  if(set.firstTime) set.firstTime = false;

  set.w_ast = w + set.Z * set.Kf * set.e;
  set.T_ast = set.w_ast / set.Z;

  double Tf;
  const bool hasTable = set.dryFricTable && !set.dryFricTable->empty();

  if(set.T_ast > set.Ts)
  {
    double dryTerm = hasTable ? (*set.dryFricTable.get())(set.w_ast) : 0.0;
    Tf = dryTerm + (set.Tc + set.Tv * set.w_ast) / set.den;
  }
  else if(set.T_ast < -set.Ts)
  {
    double dryTerm = hasTable ? (*set.dryFricTable.get())(-set.w_ast) : 0.0;
    Tf = -dryTerm + (-set.Tc + set.Tv * set.w_ast) / set.den;
  }
  else
  {
    Tf = set.T_ast;
  }

  set.e = set.Z * (set.Bf * set.e + Tf * set.dt);
  set.p_prev = set.value;

  set.torqueForce -= Tf;

  return set.torqueForce;
}

void createTable(JointValSet & set)
{
  updateDerivedParams(set);

  if(set.Tsc <= 0.0 || set.wbrk <= 0.0 || set.max < set.min)
  {
    set.dryFricTable = std::make_shared<utl::LookUpTable<double>>();
    return;
  }

  double Tsc = set.Tsc;
  double Tc = set.Tc;
  double Z = set.Z;
  double den = set.den;
  double wbrk = set.wbrk;

  auto dry = [Tsc, Tc, wbrk, Z, den](double w_ast)
  {
    double lambArg = -Z / wbrk * Tsc / den * exp((Z * Tc - w_ast) / (wbrk * den));
    return -(wbrk / Z) * utl::LambertW<0>(lambArg);
  };

  set.dryFricTable = std::make_shared<utl::LookUpTable<double>>(set.min, set.max, set.LUTstep, dry);
}

} // namespace mc_mujoco

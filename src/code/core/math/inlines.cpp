// Not a file of the original. It emits the inline functions of code/core/math's headers, so that the tests can call
// them. In the original every unity object that uses one holds a copy.
#include "code/core/math/quat.h"
#include "code/core/math/rigidtransform.h"
#include "code/core/math/vector3.h"

template ndAngle<float>::ndAngle(const ndAngle<float>&);
template void ndAngle<float>::Snap();
template void ndAngle<float>::SnapPI();
template ndAngle<float> ndAngle<float>::GetShortestDif(const ndAngle<float>&, const ndAngle<float>&);
template ndAngle<float> ndAngle<float>::RotateTowards(const ndAngle<float>&, const ndAngle<float>&, float);
template class ndAngle3<float>;
template struct Matrix44_tpl<float>;
template bool ndVec_tpl<float, 3>::operator==(const ndVec_tpl<float, 3>&) const;
template bool IsEquivalent<float>(const ndAngle3<float>&, const ndAngle3<float>&);
template void GetTRSMatrix<float>(Matrix44_tpl<float>&, const ndVec_tpl<float, 3>&, const ndAngle3<float>&,
                                  const ndVec_tpl<float, 3>&);
template Gear::Quaternion4<float> ToNormalizedQuaternion<float>(const Matrix44_tpl<float>&);
template Gear::Quaternion4<float> ToQuaternion<float>(const Matrix44_tpl<float>&);
template void NormalizeAnyWithEpsilon<float, 3>(ndVec_tpl<float, 3>&, float);

#define EMIT(name, function) __attribute__((used)) static const auto name = &function
EMIT(quatFromVectors, QuatFromVectors);
EMIT(calcAngleBetween, CalcAngleBetween);
EMIT(getRotated, GetRotated);
EMIT(getPlane, GetPlane);
EMIT(nomadSafeAcosf, NomadSafeAcosf);
EMIT(roundf, Roundf);
EMIT(frac, ndFrac);
EMIT(normalCurveInterpol, NormalCurveInterpol);
EMIT(compose, ndRigidTransform::operator*);
EMIT(setInverse, ndRigidTransform::SetInverse);

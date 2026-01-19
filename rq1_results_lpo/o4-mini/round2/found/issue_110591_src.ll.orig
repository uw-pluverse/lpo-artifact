define dso_local noundef float @src(i1 noundef %0) local_unnamed_addr #0 {
  %2 = select i1 %0, double 4.000000e+00, double 1.000000e+00
  %3 = tail call double @llvm.sqrt.f64(double %2)
  %4 = fptrunc double %3 to float
  ret float %4
}
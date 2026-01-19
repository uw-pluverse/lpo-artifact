define dso_local range(i32 1, -2147483647) i32 @src(i32 noundef %0, i32 noundef %1) local_unnamed_addr #0 {
  %3 = shl nuw i32 1, %0
  %4 = shl nuw i32 1, %1
  %5 = tail call i32 @llvm.umax.i32(i32 %3, i32 %4)
  ret i32 %5
}
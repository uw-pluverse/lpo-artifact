; cost = 3

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i32 @fun(i32 %0, i32 %1) {
entry:
  %2 = call i32 @llvm.fshl.i32(i32 %0, i32 0, i32 %1)
  ret i32 %2
}

; Function Attrs: nocallback nofree nosync nounwind speculatable willreturn memory(none)
declare i32 @llvm.fshl.i32(i32, i32, i32) #0

attributes #0 = { nocallback nofree nosync nounwind speculatable willreturn memory(none) }

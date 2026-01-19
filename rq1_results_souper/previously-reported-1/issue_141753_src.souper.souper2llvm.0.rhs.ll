; cost = 1

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i8 %0) {
entry:
  %1 = trunc i8 %0 to i1
  ret i1 %1
}

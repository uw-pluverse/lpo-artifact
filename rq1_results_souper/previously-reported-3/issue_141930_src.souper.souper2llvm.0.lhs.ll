; cost = 2

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i16 %0) {
entry:
  %1 = trunc i16 %0 to i8
  %2 = icmp slt i8 %1, 0
  ret i1 %2
}

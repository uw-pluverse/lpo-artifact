; cost = 6

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i8 %0, i8 %1) {
entry:
  %2 = trunc i8 %0 to i1
  %3 = trunc i8 %1 to i1
  %4 = select i1 %2, i1 %3, i1 false
  %5 = freeze i1 %4
  ret i1 %5
}

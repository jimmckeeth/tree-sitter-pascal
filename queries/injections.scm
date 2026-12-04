; Code in inactive conditional branches ({$ELSE} ... {$ENDIF}) is a single
; `ppInactive` node in the main tree. Re-parse it as Pascal so editors can
; still highlight it (many dim it as well, like IDEs do).
((ppInactive) @injection.content
  (#set! injection.language "pascal"))

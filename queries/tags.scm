; Tags for code navigation (symbol outlines, go to definition, find references).
; https://tree-sitter.github.io/tree-sitter/4-code-navigation.html
; Try it with: tree-sitter tags <file.pas>

; Modules ----------------------------------------------------------------------

(unit (moduleName) @name) @definition.module
(program (moduleName) @name) @definition.module
(library (moduleName) @name) @definition.module

; Types ------------------------------------------------------------------------
; Generic types are tagged by their bare name: TList<T> -> TList.

(declType
  name: [(identifier) @name (genericTpl entity: (identifier) @name)]
  type: [(declClass) (declHelper)]) @definition.class

(declType
  name: [(identifier) @name (genericTpl entity: (identifier) @name)]
  type: (declIntf)) @definition.interface

; Aliases, enums, sets, arrays, procedural types...
(declType
  name: [(identifier) @name (genericTpl entity: (identifier) @name)]
  type: (type)) @definition.type

(declEnumValue name: (identifier) @name) @definition.constant

(declConst name: (identifier) @name) @definition.constant

; Members ----------------------------------------------------------------------
; Methods are declared directly in the type or inside a visibility section.

(declClass (declProc name: (identifier) @name) @definition.method)
(declClass (declSection (declProc name: (identifier) @name) @definition.method))
(declIntf (declProc name: (identifier) @name) @definition.method)
(declIntf (declSection (declProc name: (identifier) @name) @definition.method))
(declHelper (declProc name: (identifier) @name) @definition.method)
(declHelper (declSection (declProc name: (identifier) @name) @definition.method))

(declProp name: (identifier) @name) @definition.property

; Routines ---------------------------------------------------------------------

; Routines declared in a unit's interface section.
(interface (declProc name: (identifier) @name) @definition.function)

; Implementations: plain routines, and methods (TFoo.Bar, TList<T>.Add).
(defProc header: (declProc name: (identifier) @name)) @definition.function
(defProc header: (declProc name: (genericDot rhs: (identifier) @name))) @definition.method

; Calls ------------------------------------------------------------------------

(exprCall entity: (identifier) @name) @reference.call
(exprCall entity: (exprDot rhs: (identifier) @name)) @reference.call
(exprCall entity: (exprTpl entity: (identifier) @name)) @reference.call

; Pascal calls routines without arguments without parentheses. Only a bare name
; used as a statement is certainly a call; `X := Foo` could be a variable read.
(statement . (identifier) @name .) @reference.call
(statement . (exprDot rhs: (identifier) @name) .) @reference.call

(inherited (identifier) @name) @reference.call

; Type references --------------------------------------------------------------

(typeref (identifier) @name) @reference.type
(typeref (typerefDot rhs: (identifier) @name)) @reference.type
(typerefTpl entity: (identifier) @name) @reference.type
(typerefArgs (identifier) @name) @reference.type

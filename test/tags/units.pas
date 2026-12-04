unit Shapes;
//   ^ definition.module

interface

type
  TColor = (Red, Green);
//^ definition.type
//          ^ definition.constant

  IShape = interface
//^ definition.interface
    function Area: Double;
//           ^ definition.method
  end;

  TShape = class(TInterfacedObject, IShape)
//^ definition.class
//               ^ reference.type
  public
    constructor Create;
//              ^ definition.method
    property Color: TColor read FColor;
//           ^ definition.property
  end;

  TList<T> = class
//^ definition.class
  end;

const
  MaxShapes = 10;
//^ definition.constant

procedure Draw(S: TShape);
//        ^ definition.function
//                ^ reference.type

implementation

constructor TShape.Create;
//                 ^ definition.method
begin
  inherited Create;
//          ^ reference.call
end;

procedure Draw(S: TShape);
//        ^ definition.function
begin
  S.Free;
//  ^ reference.call
  Writeln(S.Area);
//^ reference.call
  Draw(S);
//^ reference.call
end;

end.

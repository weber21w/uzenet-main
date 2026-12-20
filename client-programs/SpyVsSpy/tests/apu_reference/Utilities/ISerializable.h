#pragma once
class Serializer;
class ISerializable { public: virtual void Serialize(Serializer&) = 0; };

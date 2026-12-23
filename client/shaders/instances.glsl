// The matrices and looks that Instances in instances.cc sent. An instance is
// 4 texels of its look, then the 3 rows of each of its bones' matrices, from
// the mesh to the world.

in vec4 vertexBoneIndices;
in vec4 vertexBoneWeights;
uniform highp sampler2D instanceMap;
// First texel, and texels per instance.
uniform ivec2 instances;

struct Placed {
  vec4 x;
  vec4 y;
  vec4 z;
};

vec4 InstanceTexel(int nth) {
  int at = instances.x + gl_InstanceID * instances.y + nth;
  return texelFetch(instanceMap, ivec2(at & 1023, at >> 10), 0);
}

Placed BonePlace(float bone) {
  int row = 4 + 3 * int(bone);
  return Placed(InstanceTexel(row), InstanceTexel(row + 1),
                InstanceTexel(row + 2));
}

Placed InstancePlace() {
  Placed place = BonePlace(vertexBoneIndices.x);
  // Most corners are on one bone.
  if (vertexBoneWeights.x < 1.0) {
    place.x *= vertexBoneWeights.x;
    place.y *= vertexBoneWeights.x;
    place.z *= vertexBoneWeights.x;
    for (int i = 1; i < 4; ++i) {
      float weight = vertexBoneWeights[i];
      if (weight > 0.0) {
        Placed other = BonePlace(vertexBoneIndices[i]);
        place.x += other.x * weight;
        place.y += other.y * weight;
        place.z += other.z * weight;
      }
    }
  }
  return place;
}

vec3 PlaceAt(Placed place, vec3 at) {
  return vec3(dot(place.x, vec4(at, 1.0)), dot(place.y, vec4(at, 1.0)),
              dot(place.z, vec4(at, 1.0)));
}

// Squares of the lengths of the mesh's axes in the world.
vec3 PlaceSize(Placed place) {
  return place.x.xyz * place.x.xyz + place.y.xyz * place.y.xyz +
         place.z.xyz * place.z.xyz;
}

// By the inverse transpose, for a mesh stretched along its axes.
vec3 PlaceNormal(Placed place, vec3 size, vec3 along) {
  vec3 at = along / max(size, 1e-12);
  return vec3(dot(place.x.xyz, at), dot(place.y.xyz, at),
              dot(place.z.xyz, at));
}

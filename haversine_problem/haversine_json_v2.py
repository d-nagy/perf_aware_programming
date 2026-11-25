"""
haversine_json.py with all the obvious improvements I could think of, without
having finished the course.

Run with `uv run --with orjson haversine_json_v2.py`
"""

import time
from math import asin, cos, radians, sin, sqrt

import orjson


def haversine_of_degrees(
    lat0: float, lon0: float, lat1: float, lon1: float, radius: float
) -> float:
    """
    To learn more about the formula, see:
    https://en.wikipedia.org/wiki/Great-circle_distance#Computational_formulae
    https://en.wikipedia.org/wiki/Haversine_formula#formulation
    """
    dlat = radians(lat1 - lat0)
    dlon = radians(lon1 - lon0)
    lat0 = radians(lat0)
    lat1 = radians(lat1)

    # theta = central angle between two points
    # hav(theta) = haversine = "half a versed sine" = sin^2(theta / 2)
    hav_theta = (sin(dlat / 2) ** 2) + cos(lat0) * cos(lat1) * (sin(dlon / 2) ** 2)
    result = radius * 2 * asin(sqrt(hav_theta))
    return result


start_time = time.perf_counter()

with open("data_10000000_flex.json", "rb") as f:
    json_input = orjson.loads(f.read())

mid_time = time.perf_counter()

# Aim is to compute the average haversine distance between all pairs of points
earth_radius_km = 6371
sum_dist = 0
pairs = json_input["pairs"]
count_dist = len(pairs)

# You would think that making the haversine_of_degrees function take numpy
# ndarrays as input so it can be only called once and exploit numpy's optimized
# vector maths would help here.
#
# The problem is that the bottleneck becomes getting all the json_input data
# into an ndarray in the first place...
sum_dist = sum(
    haversine_of_degrees(
        pair["lat0"], pair["lon0"], pair["lat1"], pair["lon1"], earth_radius_km
    )
    for pair in pairs
)
average = sum_dist / count_dist

end_time = time.perf_counter()

print(f"Result     = {average:16.6f}")
print(f"Input      = {mid_time - start_time:16.6f} seconds")
print(f"Math       = {end_time - mid_time:16.6f} seconds")
print(f"Total      = {end_time - start_time:16.6f} seconds")
print(f"Throughput = {count_dist / (end_time - start_time):16.6f} haversines/sec")

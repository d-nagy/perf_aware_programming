"""
Baseline python implementation for the haversine distance problem which serves
as the reference throughput the course.

I typed this up from this lesson:
https://www.computerenhance.com/p/the-haversine-distance-problem

I only changed variable names to match my preferenc and made some other minor
tweaks to make it more "Pythonic", without significantly affecting the
performance (e.g. reading a file with a context manager.)
"""

import json
import time
from math import asin, cos, radians, sin, sqrt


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

with open("data_10000000_flex.json", "r") as f:
    json_input = json.load(f)

mid_time = time.perf_counter()

# Aim is to compute the average haversine distance between all pairs of points
earth_radius_km = 6371
sum_dist = 0
count_dist = 0
for pair in json_input["pairs"]:
    sum_dist += haversine_of_degrees(
        pair["lat0"], pair["lon0"], pair["lat1"], pair["lon1"], earth_radius_km
    )
    count_dist += 1
average = sum_dist / count_dist

end_time = time.perf_counter()

print(f"Result     = {average:16.6f}")
print(f"Input      = {mid_time - start_time:16.6f} seconds")
print(f"Math       = {end_time - mid_time:16.6f} seconds")
print(f"Total      = {end_time - start_time:16.6f} seconds")
print(f"Throughput = {count_dist / (end_time - start_time):16.6f} haversines/sec")

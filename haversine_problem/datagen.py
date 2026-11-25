"""
Run with `uv run --with orjson datagen.py`
"""

import time
from argparse import ArgumentParser

import numpy as np
import orjson

DEFAULT_SEED = 1234
DEFAULT_PAIRS = 10_000_000

if __name__ == "__main__":
    parser = ArgumentParser()
    parser.add_argument(
        "--pairs",
        type=int,
        required=False,
        help="number of lat/lon pairs to generate",
        default=DEFAULT_PAIRS,
    )
    parser.add_argument(
        "--seed",
        type=int,
        required=False,
        help="random seed for data generation",
        default=DEFAULT_SEED,
    )
    args = parser.parse_args()

    start_time = time.perf_counter()
    rng = np.random.default_rng(seed=args.seed)

    points = np.stack(
        (rng.uniform(-90, 90, args.pairs * 2), rng.uniform(-180, 180, args.pairs * 2)),
        axis=-1,
    ).reshape((-1, 4))
    math_time = time.perf_counter()

    pair_dicts = [
        {"lat0": arr[0], "lon0": arr[1], "lat1": arr[2], "lon1": arr[3]}
        for arr in points
    ]
    json_data = {"pairs": pair_dicts}
    dict_time = time.perf_counter()

    opts = orjson.OPT_APPEND_NEWLINE | orjson.OPT_SERIALIZE_NUMPY | orjson.OPT_INDENT_2
    with open(f"./data_{args.pairs}_flex.json", "wb") as f:
        f.write(orjson.dumps(json_data, option=opts))
    end_time = time.perf_counter()

    print(f"Pairs      = {args.pairs:16}")
    print(f"RNG        = {math_time - start_time:16.6f} seconds")
    print(f"Dict       = {dict_time - math_time:16.6f} seconds")
    print(f"Write file = {end_time - dict_time:16.6f} seconds")
    print(f"Total      = {end_time - start_time:16.6f} seconds")
    print(f"Throughput = {args.pairs / (end_time - start_time):16.6f} pairs/sec")

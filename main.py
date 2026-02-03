import csv
import matplotlib.pyplot as plt

with open('meow.csv') as f:
    f = csv.reader(f)
    next(f)    # skips header row
    dates, times, heartrates = zip(*f)

datetimes = [' '.join(datetime) for datetime in zip(dates, times)]
heartrates = list(map(int, heartrates))
x = range(len(heartrates))

plt.plot(x, heartrates)
plt.xticks(x, labels=datetimes, rotation=90)
plt.ylabel('heart rate')
plt.show()

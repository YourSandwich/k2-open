/* usr/bin/calc_psd of stock 1.1.8.0, 0x11838-0x1543c: the spectrum of a vibration test, after _psd and calc_freq_response of
   Klipper's shaper_calibrate.py, with NumCpp and kissfft. Names of functions and variables were chosen here. GPLv3. */
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <iostream>
#include <string>

#include <NumCpp.hpp>
#include <kiss_fftr.h>

enum ShmId { SHM_FREQ, SHM_PX, SHM_PY, SHM_PZ, SHM_SAMPLES };

static const double WINDOW_T_SEC = 0.5;

static const char *const names[] = {"psm_freq", "psm_px", "psm_py", "psm_pz", "psm_samples"};

const char *shm_name(int id)
{
    if (id < 0)
        return NULL;
    if (id > SHM_SAMPLES)
        return NULL;
    return names[id];
}

int write_shm(int id, nc::NdArray<double> &data)
{
    size_t size = data.size() * sizeof(double);
    const char *name = shm_name(id);

    if (name == NULL) {
        std::cout << "get shm name error!" << std::endl;
        return -1;
    }
    int fd = shm_open(name, O_RDONLY, S_IRUSR | S_IRGRP);
    if (fd >= 0) {
        std::cout << "shared memory " << name << " exist, so release it!" << std::endl;
        close(fd);
        shm_unlink(name);
    }
    fd = shm_open(name, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP);
    if (fd < 0) {
        std::cout << "shm_open " << name << " fail!" << std::endl;
        return -1;
    }
    if (ftruncate(fd, size) == -1) {
        std::cout << "ftruncate " << name << " fail!" << std::endl;
        return -1;
    }
    void *memory = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (memory == MAP_FAILED) {
        std::cout << "mmap " << name << " fail!" << std::endl;
        return -1;
    }
    double *values = (double *)memory;
    for (size_t i = 0; i < data.size(); i++)
        values[i] = data[i];
    if (munmap(memory, size) < 0)
        std::cout << "shm munmap fail!" << std::endl;
    close(fd);
    return 0;
}

nc::NdArray<double> split_into_windows(nc::NdArray<double> &x, int column, int window_size, int overlap)
{
    int step = window_size - overlap;
    int windows = (x.numRows() - overlap) / step;
    nc::NdArray<double> result(window_size, windows);

    for (int i = 0; i < window_size; i++)
        for (int j = 0; j < windows; j++)
            result(i, j) = x(i + j * step, column);
    return result;
}

nc::NdArray<double> rfftfreq(int n, double d)
{
    double value = 1.0 / (n * d);

    return nc::linspace<double>(0, n / 2, n / 2 + 1) * value;
}

nc::NdArray<double> psd(nc::NdArray<double> &data, int column, double fs, int nfft)
{
    nc::NdArray<double> window = nc::kaiser(nfft, 6.0);
    nc::NdArray<double> scale = 1.0 / nc::sum(nc::power(window, 2));
    int overlap = nfft / 2;
    nc::NdArray<double> x = split_into_windows(data, column, nfft, overlap);
    nc::NdArray<double> y = nc::repeat(window.reshape(nfft, 1), 1, x.numCols()) *
                            (x - nc::repeat(nc::mean(x, nc::Axis::ROW), nfft, 1));
    kiss_fft_scalar in[nfft];
    kiss_fft_cpx out[nfft];
    kiss_fftr_cfg config = kiss_fftr_alloc(nfft, 0, NULL, NULL);
    nc::NdArray<std::complex<double>> result(nfft / 2 + 1, y.numCols());

    for (int j = 0; (nc::uint32)j < y.numCols(); j++) {
        for (int i = 0; i < nfft; i++)
            in[i] = y(i, j);
        kiss_fftr(config, in, out);
        for (int i = 0; i <= nfft / 2; i++) {
            kiss_fft_cpx value = out[i];
            result(i, j) = std::complex<double>(value.r, value.i);
        }
    }
    free(config);
    result = nc::conj(result) * result * (scale[0] / fs);
    for (int i = 1; (nc::uint32)i < result.numRows() - 1; i++)
        for (int j = 0; (nc::uint32)j < result.numCols(); j++)
            result(i, j) *= 2.0;
    return nc::mean(nc::real(result), nc::Axis::COL);
}

static int bit_length(int value)
{
    int low = -1, high = 32;

    while (low + 1 < high) {
        int middle = (low + high) >> 1;

        if ((unsigned int)value >> middle)
            low = middle;
        else
            high = middle;
    }
    return low + 1;
}

void calc_freq_response(nc::NdArray<double> &data)
{
    int N = data.numRows();

    std::cout << "N = " << N << ", ";
    double T = data(-1, 0) - data(0, 0);
    std::cout << "T0 = " << data(0, 0) << ", ";
    std::cout << "T1 = " << data(-1, 0) << ", ";
    std::cout << "delta T = " << T << ", ";
    double fs = N / T;
    std::cout << "SAMPLING_FREQ = " << fs << ", ";
    int M = 1 << bit_length(int(fs * WINDOW_T_SEC - 1));
    std::cout << "M = " << M << std::endl;
    nc::NdArray<double> px = psd(data, 1, fs, M);
    write_shm(SHM_PX, px);
    nc::NdArray<double> py = psd(data, 2, fs, M);
    write_shm(SHM_PY, py);
    nc::NdArray<double> pz = psd(data, 3, fs, M);
    write_shm(SHM_PZ, pz);
    nc::NdArray<double> freq = rfftfreq(M, 1.0 / fs);
    write_shm(SHM_FREQ, freq);
}

static int read_samples(nc::NdArray<double> &data)
{
    const char *name = "psm_samples";
    int ret = 1;

    do {
        struct stat state;
        int fd = shm_open(name, O_RDONLY, S_IRUSR | S_IRGRP);

        if (fd < 0) {
            std::cout << "shm_open " << name << " fail!" << std::endl;
            break;
        }
        if (fstat(fd, &state) != 0) {
            std::cout << "get shm fstat fail!" << std::endl;
            break;
        }
        size_t size = state.st_size;
        std::cout << "shm_size : " << size << std::endl;
        void *memory = mmap(NULL, size, PROT_READ, MAP_SHARED, fd, 0);
        if (memory == MAP_FAILED) {
            std::cout << "mmap " << name << " fail!" << std::endl;
            break;
        }
        size_t count = *(unsigned int *)memory;
        size_t cols = 4;
        size_t rows = (count - sizeof(unsigned int)) / (cols * sizeof(double));
        std::cout << "count: " << count << std::endl;
        std::cout << "rows: " << rows << ", cols : " << cols << std::endl;
        nc::NdArray<double> samples(rows, cols);
        double *values = (double *)((char *)memory + sizeof(unsigned int));
        for (int i = 0; (size_t)i < rows; i++)
            for (int j = 0; (size_t)j < cols; j++)
                samples(i, j) = values[i * cols + j];
        std::cout << "samples[0, 0] = " << samples(0, 0) << std::endl;
        std::cout << "samples[0, 1] = " << samples(0, 1) << std::endl;
        std::cout << "samples[0, 2] = " << samples(0, 2) << std::endl;
        std::cout << "samples[0, 3] = " << samples(0, 3) << std::endl;
        if (munmap(memory, size) < 0)
            std::cout << "shm munmap fail!" << std::endl;
        close(fd);
        if (shm_unlink(name) < 0)
            std::cout << "shm_unlink fail!" << std::endl;
        data = samples;
        ret = 0;
    } while (0);
    return ret;
}

int main(void)
{
    nc::NdArray<double> data;

    if (read_samples(data) != 0)
        return 1;
    calc_freq_response(data);
    return 0;
}

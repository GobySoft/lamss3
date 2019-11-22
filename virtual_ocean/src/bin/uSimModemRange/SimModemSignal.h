#ifndef SIMMODEMSIGNAL_HEADER
#define SIMMODEMSIGNAL_HEADER

#include <string>
#include <vector>
#include <math.h>
#include "MOOS/libMOOS/MOOSLib.h"
#include "MOOS/libMOOS/Utils/MOOSUtils.h"
#include "MBUtils.h"
#include "goby/moos/goby_moos_app.h"
#include "lamss/lib_newmat10D/newmatap.h"
#include "lamss/lib_bellhop/iBellhop_messages.pb.h" 
#include "goby/moos/moos_protobuf_helpers.h"
#include "SimModemRange_config.pb.h"

// gsl fft stuff etc
#include <gsl/gsl_errno.h>
#include <gsl/gsl_matrix.h>
#include <gsl/gsl_rng.h>
#include <gsl/gsl_randist.h>
#include <gsl/gsl_fft_halfcomplex.h>


// from lib_henrik_util

#include "lamss/lib_henrik_util/CVectorUtils.h"
#include "lamss/lib_henrik_util/CConvolve.h"
#include "lamss/lib_henrik_util/Random.h"
#include "lamss/lib_henrik_util/CCovMat.h"

class CSensor
{
 public:
  vector<double> spectrum;
  bool initSpectrum(int nfft_in);
  bool clearSpectrum();
  bool putSpectrum(vector<double> spec_in);
  bool addToSpectrum(vector<double> spec_in);
  vector<double> getSpectrum();
  vector<double> timeseries();

 protected:
  int nfft;
};

class CAcousticTransmission
{
 public:
  std::string source;
  std::string receiver;
  bool new_transmit;
  bool ready;
  bool ready_impulse_response;
  bool new_impulse_response;
  bool initialized;
  double last_impulse_response;
  double timestamp;
  double file_timestamp;
  CConvolve convolve;
  std::string replica_path;
  ImpulseResponse impulse_response;
  std::vector<double> replica;
  std::vector<std::vector<double> > signal_block;
  std::vector<std::vector<double> > signal;
  bool first_transmit;
  double last_file_init;
  bool new_file;
  bool wrote_file;
};

class SimModemRange : public goby::moos::GobyMOOSApp
{
  public:
    static void* driver_library_handle_;
    static SimModemRange* get_instance();

  private:
    SimModemRange(SimModemRangeConfig& cfg);
    ~SimModemRange() { }

    // synchronous event
    void loop();    
    void slow_loop(double curr_time);
    double slow_loop_period;

    // mail handlers

    void handle_array_gain(const CMOOSMsg& msg);
    void handle_transmit_request(const CMOOSMsg& msg);
    void handle_impulse_response(const CMOOSMsg& msg);

    SimModemRangeConfig& cfg_;
    double last_slow_loop_t_;
    
    static SimModemRange* inst_;    

  protected:

    double acomms_frequency;

    CmyVectorUtils vecUtils;
    // noise covariances
    std::vector<CovMat> noise_covar;

    bool createAcousticTransmission(std::string source, 
				    std::string receiver,
				    double timestamp, std::string replica_path);
    bool doneAcousticTransmission(std:: string source, std::string receiver,
				 double& timestamp, std::string& replica);
    int  findAcousticTransmission(std:: string source, std::string receiver);

    void initialize_transmission(int i, double curr_time);
    void update_transmission(int i,double curr_time);
    void write_transmission(int i);
    void request_impulse_response(int i);
    void discrete_transmission(ImpulseResponse impulse_response);    
    void test_replica();
    std::vector<double> readReplica(std::string replica_path);
    bool generate_noise_covariances(ImpulseResponse impulse_response);
    bool read_covmat_file(ImpulseResponse impulse_response);
    bool generate_noise_spectrum(ImpulseResponse impulse_response);
    void correlated_noise(ImpulseResponse impulse_response,
			  int num_samples,
			  std::vector<vector<double> >& noise);
    
    CRandom rand_gen;

    ArrayGain array_gain;

    double noise_level;
    double noise_std;

    double surface_rms_roughness;
    double surface_roughness_loss;
    double bottom_rms_roughness;
    double bottom_roughness_loss;

    std::vector<std::vector<double> > noise;
    // Sensor arrays
    std::vector<CSensor> hydrophones;

    std::vector<CAcousticTransmission> transmission;
};

#endif 


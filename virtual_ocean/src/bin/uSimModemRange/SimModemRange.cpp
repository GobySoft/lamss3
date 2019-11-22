// copyright 2017 H. Schmidt henrik@mit.edu
// 
// this file is part of lamss-shared-shared, a collection of MOOS
// processes for underwater acoustic simulation
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This software is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this software.  If not, see <http://www.gnu.org/licenses/>.

#include "SimModemRange.h"
#include <sstream>
#include <cstring>
#include <boost/lexical_cast.hpp>
#include <boost/assign.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/foreach.hpp>
#include <boost/math/special_functions.hpp>


#include "goby/version.h"
#if GOBY_VERSION_MAJOR >= 2
#include "goby/moos/moos_string.h"
using goby::moos::val_from_string;
#else
#include "goby/util/string.h"
using goby::util::val_from_string;
#endif

//#include "goby/util/time.h"

using namespace std;

using namespace goby::util::logger;
using namespace goby::util::logger_lock;
namespace gpb = goby::moos::protobuf;
using goby::common::goby_time;
using goby::glog;

const double pi = 3.14159;

boost::shared_ptr<SimModemRangeConfig> master_config;
SimModemRange* SimModemRange::inst_ = 0;
void* SimModemRange::driver_library_handle_= 0;

int main(int argc, char * argv[])
{
    return goby::moos::run<SimModemRange>(argc, argv);
}

SimModemRange* SimModemRange::get_instance()
{
    if(!inst_)    {
        master_config.reset(new SimModemRangeConfig);
        inst_ = new SimModemRange(*master_config);
    }
    return inst_;
}

SimModemRange::SimModemRange(SimModemRangeConfig& cfg)
  : goby::moos::GobyMOOSApp(&cfg),
    cfg_(cfg),
    noise_level(cfg_.noise_level()),
    acomms_frequency(cfg_.acomms_frequency()),
    surface_rms_roughness(cfg_.surface_rms_roughness()),
    surface_roughness_loss(cfg_.surface_roughness_loss()),
    bottom_rms_roughness(cfg_.bottom_rms_roughness()),
    bottom_roughness_loss(cfg_.bottom_roughness_loss())
{

  set_ignore_stale(false);
  
  // set up subscriptions before starting separate thread

  subscribe("MODEM_ARRAY_GAIN", &SimModemRange::handle_array_gain, this);
  subscribe("TRANSMIT_REQUEST", &SimModemRange::handle_transmit_request, this);
  subscribe("IMPULSE_RESPONSE", &SimModemRange::handle_impulse_response, this);

  //
  glog.is(VERBOSE) && glog << cfg_.DebugString() << std::endl;
  //
  // Initialize
  //

  int samples = 10.0*cfg_.sampling_frequency();
  CConvolve dummy;
  noise.resize(1);
  dummy.create_white_noise(1,samples,cfg_.noise_level(),
			   cfg_.sampling_frequency(), noise);
  test_replica();
  slow_loop_period = 10; 


}

void SimModemRange::handle_array_gain(const CMOOSMsg& msg)
{
  std::string serialized_array_gain = msg.GetString();
  parse_for_moos(serialized_array_gain, &array_gain);

}

void SimModemRange::handle_transmit_request(const CMOOSMsg& msg)
{
  TransmitRequest transmit_request;
  std::string serialized_transmit_request = msg.GetString();
  parse_for_moos(serialized_transmit_request, &transmit_request);

  if (createAcousticTransmission(transmit_request.source(),
				 transmit_request.receiver(),
				 transmit_request.pingtime(),
				 transmit_request.replica_path()))
    {
      // request Impulse Funtion
      ImpulseRequest impulse_request;
      std::string serialized_impulse_request;
      impulse_request.set_source(transmit_request.source());
      impulse_request.set_receiver(transmit_request.receiver());
      impulse_request.set_sampling_frequency(cfg_.sampling_frequency());
      impulse_request.set_nfft(pow(2,cfg_.nfft_power()));
      /*
      if (cfg_.array_element_size() > 0)
	{
	  ImpulseRequest::ArrayElement* element = 0;
	  for (int i=0; i< cfg_.array_element_size(); i++)
	    {
	      element = impulse_request.add_array_element();
	      element -> set_x_offset(cfg_.array_element(i).x_offset());
	      element -> set_y_offset(cfg_.array_element(i).y_offset());
	      element -> set_z_offset(cfg_.array_element(i).z_offset());
	    }
	}
      */
      serialize_for_moos(&serialized_impulse_request, impulse_request);
      publish("IMPULSE_REQUEST", serialized_impulse_request);
      // Read replica while waiting for response
      int i = findAcousticTransmission(transmit_request.source(),
				       transmit_request.receiver());
      transmission[i].replica = readReplica(transmit_request.replica_path());
      transmission[i].new_file = false;
    }

}

void SimModemRange::handle_impulse_response(const CMOOSMsg& msg)
{
  ImpulseResponse impulse_response;
  std::string serialized_impulse_response = msg.GetString();
  parse_for_moos(serialized_impulse_response, &impulse_response);
  if (!cfg_.continuous())
    {
      discrete_transmission(impulse_response);
    }
  else
    {
      for (int i = 0; i < transmission.size(); i++)
	{
	  if (MOOSStrCmp(transmission[i].source,impulse_response.source()) &&
	      MOOSStrCmp(transmission[i].receiver,impulse_response.receiver()))
	    {
	      int num_elem = impulse_response.number_array_elements();
	      if (impulse_response.raytrace_size() > 0)
		if( num_elem != impulse_response.raytrace(0).element_size())
		  {
		    glog << "number_array_elements: " << num_elem
			 << ", raytrace(0).element_size: "
			 << impulse_response.raytrace(0).element_size()
			 << endl;
		  throw(std::runtime_error(
		    "number_array_elements inconsistency in ImpulseResponse"));
		  }
	      transmission[i].impulse_response = impulse_response;
	      transmission[i].ready_impulse_response = true;
	      transmission[i].new_impulse_response = true;
	      transmission[i].last_impulse_response = MOOSTime();
	    }
	}
    }
}

void SimModemRange::test_replica()
{
  int samples = cfg_.sampling_frequency();
  vector<double> test;
  test.resize(samples);
  double f =cfg_.acomms_frequency();
  double bw = f*0.2;
  double dt = 1.0/samples;
  for (int i=0; i<samples; i++)
    test[i] = sin(2*M_PI*(f-bw*0.5+i*bw/samples)*i*dt);
  
  FILE * test_file;
  std::string path = "../.tmp/test.dat";
  if ( (test_file = fopen(path.c_str(), "wb"))  != NULL)
    {
      for (int j=0; j<test.size(); j++)
	{
	  float sample = test[j];
	  fwrite(&sample, sizeof(float),1,test_file);
	}
      fclose(test_file);
    }

}
void SimModemRange::loop()
{
  
  double curr_time = MOOSTime();

  if (cfg_.continuous())
    {
      for (int i=0; i<transmission.size(); i++)
	{
	  if (transmission[i].ready_impulse_response)
	    {
	      int num_elem = transmission[i].impulse_response.number_array_elements();
	      // Is this a new transmit or do we have to write a file and start a new one?
	      if (transmission[i].first_transmit)
		{
		  transmission[i].signal.resize(num_elem);
		  for (int j=0; j<num_elem; j++)
		    transmission[i].signal[j].clear();
		  transmission[i].first_transmit = false;
		  glog.is(DEBUG1) && glog << "Initiating new modem pair" << std::endl;
		}
	  
	      // Did we get a new ping request? delay new file by min_delay
	      if (transmission[i].new_transmit)
		{
		  glog.is(DEBUG1) && glog << "Initiating new ping transmission" << std::endl;
		  //transmission[i].new_file = false;
		  initialize_transmission(i,curr_time);
		  transmission[i].initialized = true;
		  //	      transmission[i].new_impulse_response = false;
		  transmission[i].new_transmit = false;
		  transmission[i].new_file = false;
		  transmission[i].wrote_file = false;
		  transmission[i].convolve.set_signal_timestamp(curr_time);
		}

	      if (cfg_.continuous() && transmission[i].new_impulse_response)
		{
		  // Update impulse_response if changed.
		  transmission[i].convolve.update_ray_table(transmission[i].impulse_response);
		  // glog.is(DEBUG1) && glog << "Updating impulse_response" << std::endl;
		  transmission[i].new_impulse_response = false;
		}

	      if (transmission[i].initialized
		  && !transmission[i].new_file
		  && !transmission[i].wrote_file )
		{
		  if ( curr_time-transmission[i].timestamp >=
		       transmission[i].convolve.get_min_delay() - 0.05*cfg_.file_duration()) 
		    {
		      for (int j=0; j<num_elem; j++)
			transmission[i].signal[j].clear();
		      transmission[i].file_timestamp = curr_time;
		      transmission[i].last_file_init = curr_time;
		      transmission[i].new_file = true;
		      transmission[i].wrote_file = false;
		      glog.is(DEBUG1) && glog << ">>>>> Clearing signal. starting new file"
					      << " file_start - pingtime: "
					      << transmission[i].file_timestamp - transmission[i].timestamp
					      <<  std::endl;
		    }
		  /*
		    else
		    glog.is(DEBUG1) && glog << "dt=" 
		    << curr_time-transmission[i].timestamp 
		    << " ,min_delay="
		    << transmission[i].convolve.get_min_delay() 
		    << std::endl;
		  */
		}

	      if (transmission[i].new_file &&
		  curr_time - transmission[i].last_file_init >= cfg_.file_duration() && 
		  curr_time -transmission[i].last_file_init < cfg_.file_duration()+1)
		{
		  write_transmission(i);
		  transmission[i].new_file = false;
		  transmission[i].wrote_file = true;
		}
	      if (transmission[i].initialized)
		{
		  update_transmission(i,curr_time);
		}
	    }
	  // request ne impulse respons
	  if (curr_time - transmission[i].last_impulse_response >= 
	      cfg_.impulse_response_interval())
	    request_impulse_response(i);
	}
    }
  // process some events at a slower rate
  //const int slow_loop_period = 10;
  
  if(curr_time > last_slow_loop_t_ + slow_loop_period)
    slow_loop(curr_time);
  
}

void SimModemRange::slow_loop(double curr_time)
{

  // Here we should add slow loop actions.

  last_slow_loop_t_ = curr_time;
}

bool SimModemRange::createAcousticTransmission(std::string source, 
						 std::string receiver,
						 double timestamp, 
						 std::string replica_path) 
{
  for (int i = 0; i < transmission.size(); i++)
    {
      if (MOOSStrCmp(transmission[i].source,source) &&
	  MOOSStrCmp(transmission[i].receiver,receiver))
	{
	  transmission[i].timestamp = timestamp;
	  transmission[i].ready = false;
          transmission[i].new_transmit = true;
          transmission[i].first_transmit = false;
          transmission[i].initialized = false;
	  transmission[i].new_file = false;
	  transmission[i].wrote_file = false;
	  return(true); 
	}
    }
  // make new contact
  CAcousticTransmission new_transmission;
  new_transmission.source = source;
  new_transmission.receiver = receiver;
  new_transmission.replica_path = replica_path;
  new_transmission.timestamp = timestamp;
  new_transmission.ready = false;
  new_transmission.new_transmit =true;
  new_transmission.ready_impulse_response = false;
  new_transmission.new_impulse_response = false;
  new_transmission.signal.clear();
  new_transmission.first_transmit = true;
  new_transmission.initialized = false;
  new_transmission.last_file_init = timestamp;
  new_transmission.new_file = false;
  new_transmission.wrote_file = false;
  transmission.push_back(new_transmission);
  glog.is(DEBUG1) && glog << "Transmission" << " created " << endl;
  glog.is(DEBUG1) && glog << "source: " << source << endl;
  glog.is(DEBUG1) && glog << "receiver: " << receiver << endl;
  return(true);
}

std::vector<double> SimModemRange::readReplica(std::string replica_path)
{
  // First let's get the replica
  FILE * replica_file;
  int replica_samples = 0;
  vector<double> replica;
  if ( (replica_file=fopen(replica_path.c_str(), "rb")) != NULL)
    {
      float sample;
      while (fread(&sample, sizeof(float),1,replica_file))
	{
	  // The following is for non-real time code
	  // replica.push_back(double(sample)*signal_calibration);
	  replica.push_back(double(sample));
	  replica_samples++;
	}
      fclose(replica_file);

      return(replica);
    }
  else
    {
      glog << "Unable to open replica file: "  << replica_path << endl;
      exit(EXIT_FAILURE);
    }
}

int SimModemRange::findAcousticTransmission(std::string source,
					 std::string receiver)
{
  for (int i = 0; i < transmission.size(); i++)
    {
      if (MOOSStrCmp(transmission[i].source,source) &&
	  MOOSStrCmp(transmission[i].receiver,receiver))
	{
	  return(i); 
	}
    }
  // not found, something wrong, return -1
  return(-1);
}

bool SimModemRange::doneAcousticTransmission(std::string source, 
					     std::string receiver, 
					     double& timestamp,
					     std::string& replica_path )
{
  for (int i = 0; i < transmission.size(); i++)
    {
      if (MOOSStrCmp(transmission[i].source,source) &&
	  MOOSStrCmp(transmission[i].receiver,receiver))
	{
	  replica_path = transmission[i].replica_path;
	  return(transmission[i].ready);
	}
    }
  return(false);
}

void SimModemRange::initialize_transmission(int i, double curr_time)
{
  double timestamp;
  int blocksize = cfg_.sampling_frequency()/cfg_.common().app_tick();
  transmission[i].convolve.initialize(blocksize,
				      curr_time,
				      cfg_.sampling_frequency(),
				      noise_level,
				      cfg_.acomms_frequency(),
				      cfg_.surface_rms_roughness(),
				      cfg_.surface_roughness_loss(),
				      cfg_.source_calibration_db(),
				      cfg_.receiver_calibration_db(),
				      transmission[i].impulse_response,
				      array_gain,
				      timestamp,
				      transmission[i].signal_block);
}

void SimModemRange::update_transmission(int i, double curr_time)
{
  if (transmission[i].ready_impulse_response)
    {
      int num_elem = transmission[i].impulse_response.number_array_elements();
      transmission[i].signal_block.resize(num_elem);
      for (int j=0; j<num_elem; j++)
	transmission[i].signal_block[j].clear();
      int blocksize = cfg_.sampling_frequency()/cfg_.common().app_tick();
      // extract current replica block
      int replica_index = (curr_time - transmission[i].timestamp)*cfg_.sampling_frequency();
      std::vector<double> rep_block;
      rep_block.resize(blocksize);
      int cnt = 0;
      for (int k=0; k<blocksize; k++)
	if (k+replica_index < transmission[i].replica.size() && k+replica_index >= 0)
	  {
	    rep_block[k] = transmission[i].replica[k+replica_index];
	    cnt++;
	  }
	else
	  rep_block[k] = 0.0;
      // clear signal_block
      double block_timestamp;

      //      glog.is(DEBUG1) && glog << "Adding signal block" << std::endl;

      transmission[i].convolve.next_signal_block(block_timestamp,
						 noise,rep_block,
						 transmission[i].signal_block);

      
      if (transmission[i].new_file)
	{
	  double filetime = transmission[i].file_timestamp; 
	  glog.is(DEBUG2) && glog << "Post-block:"
				  << " replica time="
				  << transmission[i].convolve.get_replica_timestamp()-filetime
				  << " signal time="
				  << transmission[i].convolve.get_signal_timestamp()-filetime
				  << " block time="
				  << transmission[i].convolve.get_block_timestamp()-filetime
				  << " min_delay="
				  << transmission[i].convolve.get_min_delay()
				  << " max_delay="
				  << transmission[i].convolve.get_max_delay()
				  << " replica_size="
				  << transmission[i].convolve.get_replica_size()
				  << std::endl;
	}
      
      // append to signal
      for (int k=0; k<transmission[i].signal.size(); k++)
	{
	  int size = transmission[i].signal[k].size();
	  transmission[i].signal[k].resize(size+blocksize);
	  for (int l=0; l<blocksize; l++)
	    transmission[i].signal[k][l+size] =
	      transmission[i].signal_block[k][l];
	}
    }
}

void SimModemRange::request_impulse_response(int i)
{
  // request Impulse Funtion
  ImpulseRequest impulse_request;
  std::string serialized_impulse_request;
  impulse_request.set_source(transmission[i].source);
  impulse_request.set_receiver(transmission[i].receiver);
  impulse_request.set_sampling_frequency(cfg_.sampling_frequency());
  impulse_request.set_nfft(pow(2,cfg_.nfft_power()));
  /*
  if (cfg_.array_element_size() > 0)
    {
      ImpulseRequest::ArrayElement* element = 0;
      for (int j=0; j< cfg_.array_element_size(); j++)
	{
	  element = impulse_request.add_array_element();
	  element -> set_x_offset(cfg_.array_element(j).x_offset());
	  element -> set_y_offset(cfg_.array_element(j).y_offset());
	  element -> set_z_offset(cfg_.array_element(j).z_offset());
	}
    }
  */
  serialize_for_moos(&serialized_impulse_request, impulse_request);
  publish("IMPULSE_REQUEST", serialized_impulse_request);
}

void SimModemRange::write_transmission(int i)
{
  std::string buf = transmission[i].replica_path;
  std::string basename = MOOSChomp(buf,".dat");
  std::string base_path = basename + "_" + 
    transmission[i].source + 
    "_" +
    transmission[i].receiver;
  std::string signal_path;
  if (cfg_.save_files())
    {
      signal_path =  base_path + "_" + 
	goby::common::goby_file_timestamp() + ".dat";
      
    }
  else
    {
      signal_path = base_path + ".dat";
    }
  FILE * signal_file;
  if ( (signal_file = fopen(signal_path.c_str(), "wb"))  != NULL)
    {
      int num_chan = transmission[i].signal.size();
      int num_samp = transmission[i].signal[0].size(); 
      //      fwrite(&num_chan, sizeof(int), 1);
      //      fwrite(&num_samp, sizeof(int), 1);
      
      for (int k=0; k<transmission[i].signal.size(); k++)
	for (int j=0; j<transmission[i].signal[k].size(); j++)
	  {
	    double sample = (double) transmission[i].signal[k][j];
	    fwrite(&sample, sizeof(double),1,signal_file);
	  }
      fclose(signal_file);
      std::string latest_path = base_path + "_latest.dat";
      std::string cmd = "rm -f " + latest_path + "; " +
	"ln -s " + signal_path + " " + latest_path;
      system(cmd.c_str());
      //      if (transmission[i].signal.size() > 0)
	glog.is(DEBUG1) && glog << "Wrote file "
				<< signal_path 
				<< " Channels: " 
				<< transmission[i].signal.size()
				<< " Samples: "
				<< transmission[i].signal[0].size() << std::endl;

      //      if (transmission[i].replica.size() <= 0)
	{
	  TransmitResponse transmit_response;
	  std::string serialized_transmit_response;
	  transmit_response.set_source(transmission[i].source);
	  transmit_response.set_receiver(transmission[i].receiver);
	  transmit_response.set_pingtime(transmission[i].timestamp);
	  transmit_response.set_timestamp(transmission[i].file_timestamp);
	  transmit_response.set_file(signal_path);
	  transmit_response.set_channels(transmission[i].signal.size());
	  transmit_response.set_samples(transmission[i].signal[0].size());

	  serialize_for_moos(&serialized_transmit_response, transmit_response);
	  publish("TRANSMIT_RESPONSE", serialized_transmit_response);	  
	  transmission[i].ready = true;
	}

    }
  else
    {
      glog << "Unable to open transmitted signal file: "  << signal_path 
	   << endl;
      exit(EXIT_FAILURE);
    }
  
}

void SimModemRange::discrete_transmission(ImpulseResponse impulse_response)
{
  for (int i = 0; i < transmission.size(); i++)
    {
      if (MOOSStrCmp(transmission[i].source,impulse_response.source()) &&
	  MOOSStrCmp(transmission[i].receiver,impulse_response.receiver()))
	{
	  // Parse the ray solution and convolve with replica
  
	  double timestamp;
	  // beginning real time code
	  int num_elem = impulse_response.number_array_elements();
	  transmission[i].signal.resize(num_elem);
	  for (int j=0; j<num_elem; j++)
	    transmission[i].signal[j].clear();
	  int blocksize = 1000;
	  int num_blocks = transmission[i].replica.size()/blocksize;
	  CConvolve convolve;
	  convolve.initialize(blocksize,transmission[i].timestamp,
			      cfg_.sampling_frequency(),
			      noise_level,
			      cfg_.acomms_frequency(),
			      cfg_.surface_rms_roughness(),
			      cfg_.surface_roughness_loss(),
			      cfg_.source_calibration_db(),
			      cfg_.receiver_calibration_db(),
			      impulse_response,
			      array_gain,
			      timestamp,transmission[i].signal);
	  // Add 4*block duration of noise section at beginning
	  // ( taken from the 8 added to end in CConvolve)
	  timestamp -= 4*blocksize/cfg_.sampling_frequency();
	  convolve.set_signal_timestamp(timestamp);
	  if (impulse_response.number_array_elements() > 1)
	    {
	      int samples = 5*cfg_.sampling_frequency();
	      if (impulse_response.has_covariance_file())
		// Generate correlated noise
		correlated_noise(impulse_response,samples,noise);
	      else
		// generate white noise
		convolve.create_white_noise(impulse_response.number_array_elements(),
					    samples,cfg_.noise_level(),
					   cfg_.sampling_frequency(), noise);
	    }
	  for (int j=0; j<num_blocks; j++)
	    {
	      std::vector<double> rep_block;
	      rep_block.resize(blocksize);
	      for (int k=0; k<blocksize; k++)
		rep_block[k] = transmission[i].replica[k+j*blocksize];
	      convolve.signal_block(rep_block,noise,transmission[i].signal);
	    }
	  convolve.finalize(noise,transmission[i].signal);
	  // end of real time code
	  std::string buf = transmission[i].replica_path;
	  std::string basename = MOOSChomp(buf,".dat");
	  std::string base_path = basename + "_" + 
	    transmission[i].source + 
	    "_" +
	    transmission[i].receiver;
	  std::string signal_path;
	  if (cfg_.save_files())
	    {
	      signal_path =  base_path + "_" + 
		goby::common::goby_file_timestamp() + ".dat";
      
	    }
	  else
	    {
	      signal_path = base_path + ".dat";
	    }
	  FILE * signal_file;
	  if ( (signal_file = fopen(signal_path.c_str(), "wb"))  != NULL)
	    {
	      for (int k=0; k<transmission[i].signal.size(); k++)
		for (int j=0; j<transmission[i].signal[k].size(); j++)
		  {
		    double sample = (double) transmission[i].signal[k][j];
		    fwrite(&sample, sizeof(double),1,signal_file);
		  }
	      fclose(signal_file);
	      std::string latest_path = base_path + "_latest.dat";
	      std::string cmd = "rm -f " + latest_path + "; " +
		"ln -s " + signal_path + " " + latest_path;
	      system(cmd.c_str()); 
	    }
	  else
	    {
	      glog << "Unable to open transmitted signal file: "  << signal_path 
		   << endl;
	      exit(EXIT_FAILURE);
	    }
  
	  TransmitResponse transmit_response;
	  std::string serialized_transmit_response;

	  transmit_response.set_source(transmission[i].source);
	  transmit_response.set_receiver(transmission[i].receiver);
	  transmit_response.set_pingtime(transmission[i].timestamp);
	  transmit_response.set_timestamp(timestamp);
	  transmit_response.set_file(signal_path);
	  transmit_response.set_channels(transmission[i].signal.size());
	  transmit_response.set_samples(transmission[i].signal[0].size());

	  serialize_for_moos(&serialized_transmit_response, transmit_response);
	  publish("TRANSMIT_RESPONSE", serialized_transmit_response);	  
	  transmission[i].ready = true;
	  return;
	}
    }
}

bool SimModemRange::generate_noise_covariances(ImpulseResponse impulse_response)
{
  int ndim = impulse_response.number_array_elements();
  double sampling_frequency = cfg_.sampling_frequency();
  int nfft = pow(2,cfg_.nfft_power());
  int num_freqs = nfft/2+1;
  double nl = impulse_response.noise_level();
  
  glog.is(DEBUG1) && glog << "nl=" << nl
			  << ", sampling_frequency=" << sampling_frequency
			  << ", nfft=" << nfft << endl;

  double p_intens = pow(10.0,nl/10) 
    * sampling_frequency * 0.5 * nfft;
  double rho = 1000;
  // Compute correlated noise only for spectrum of 
  // interest
  double delta_f = sampling_frequency/nfft;
  double minimum_frequency = cfg_.acomms_frequency()-0.5*cfg_.acomms_bandwidth();
  double maximum_frequency = cfg_.acomms_frequency()+0.5*cfg_.acomms_bandwidth();
  int i_first = 0;
  if (minimum_frequency >= 0)
    i_first = int(minimum_frequency/delta_f);
  int i_last = num_freqs;
  if (maximum_frequency < 0.5*sampling_frequency)
    i_last = int(maximum_frequency/delta_f);
  
  // Initialize covariances with white noise    

  noise_covar.clear();
  vector<complex<double> > wncov;
  CovMat dummycov;
  // first fill in white noise at all frequencies
  wncov.clear();
  wncov = vecUtils.zzeros(ndim,ndim);
	  
  for (int i_frq = 0; i_frq< num_freqs; i_frq++)
    {
      double freq = i_frq*sampling_frequency/nfft; 
      double k = 2*M_PI*freq/impulse_response.receiver_sound_speed();
      for (int i=0; i< ndim; i++)
	wncov[i*(1+ndim)] = p_intens;
      
      dummycov.putCovMat(ndim,freq,wncov);
      // create diagonal cholesky
      dummycov.wnChol();
      noise_covar.push_back(dummycov);
    }
  // Now get the correlated noise covariances for the frequancy band of interest
  if (impulse_response.has_covariance_file())
    read_covmat_file(impulse_response);
  return(true);
}

// Correlated noise functions (adapted from uSimPassiveSonar)

bool SimModemRange::read_covmat_file(ImpulseResponse impulse_response)

{
  string covmat_file = impulse_response.covariance_file();
  FILE * cov_data_file;
  if ( (cov_data_file = fopen(covmat_file.c_str(), "rb")) == NULL)
    {
      glog << "Unable to open a file: " <<  covmat_file << endl;
      glog << "Does the directory exist?" << endl;
      glog << "Does base_dir_name begin and end with a forward slash?" << endl;
      glog << "Do you have permission to write to that directory?" << endl;
      exit(EXIT_FAILURE);
    }
  else
    {
      glog.is(DEBUG2) && glog << "Start reading file" << endl;
      double t_req;
      fread(&t_req, sizeof(double), 1 , cov_data_file);

      double nl_req;
      fread(&nl_req, sizeof(double), 1 , cov_data_file);
      double nl_now = impulse_response.noise_level() ;
      // nl_now and nl_req should be identical, but legacy from uSimPassiveSonar
      double facamp = pow(10.0,(nl_now-nl_req)/20.0);
      double faccov = facamp*facamp;
      double f_min, f_max, df;
      fread(&f_min, sizeof(double), 1 , cov_data_file);
      fread(&f_max, sizeof(double), 1 , cov_data_file);
      fread(&df, sizeof(double), 1 , cov_data_file);
      int i_first, i_last;
      fread(&i_first, sizeof(int), 1 , cov_data_file);
      fread(&i_last, sizeof(int), 1 , cov_data_file);

      int num_sensors;
      fread(&num_sensors, sizeof(int), 1 , cov_data_file);
      if (num_sensors != impulse_response.number_array_elements())
	{
	  glog << "Something wrong: num_sensors inconsistent in covmat_file"
	       << endl;
	  glog << "num_sensors: file " << num_sensors
	       << " impulse_response: " << impulse_response.number_array_elements() << endl;
	  exit(EXIT_FAILURE);
	}	  
      glog.is(DEBUG1) && glog << "Done reading header, i_first=" << i_first
			      << ", i_last=" << i_last
			      << ", num-sensors=" << num_sensors<< endl;
      for (int f_iter=i_first; f_iter <= i_last; f_iter++)
	{
	  
	  vector<complex<double> > covmat;
	  vector<complex<double> > chollow;
	  double f;

	  fread(&f, sizeof(double), 1 , cov_data_file);

	  int num = num_sensors*(num_sensors+1)/2;
	  for (int i=0; i<num; i++)
	    {
	      float rr,ri;
	      fread(&rr, sizeof(float), 1 , cov_data_file);
	      fread(&ri, sizeof(float), 1 , cov_data_file);
	      covmat.push_back(faccov*complex<double>(double(rr),double(ri)));
	    }
	  noise_covar[f_iter].putCovLow(num_sensors, f, covmat);
	  for (int i=0; i<num; i++)
	    {
	      float rr,ri;
	      fread(&rr, sizeof(float), 1 , cov_data_file);
	      fread(&ri, sizeof(float), 1 , cov_data_file);
	      chollow.push_back(facamp*complex<double>(double(rr),double(ri)));
	    }
	  noise_covar[f_iter].putCholLow(num_sensors, f, chollow);
	}

      fclose (cov_data_file);
      glog.is(VERBOSE) && glog << "Read Covariance file: " << covmat_file 
			       << endl;
    }
  return(true);  
}

bool SimModemRange::generate_noise_spectrum(ImpulseResponse impulse_response)
{

  int num_sensors = impulse_response.number_array_elements();
  int nfft = pow(2,cfg_.nfft_power());
  int num_freqs = nfft/2+1;
  
  // Initialize signal spectra
  hydrophones.resize(num_sensors);
  
  for (int elem_iter=0; elem_iter < num_sensors; elem_iter++)
    {
      hydrophones[elem_iter].initSpectrum(nfft);
    }
  
  // set dc covarince to 0.0

  vector<complex<double> > noise_realization = vecUtils.zzeros(num_sensors,1);
  
  //  glog.is(DEBUG2) && glog << "Noise realization generation started, num covars="
  //			   << noise_covar.size() << endl;
  for (int f_iter=1; f_iter < num_freqs; f_iter++)
    {
             
      vector<complex<double> > realization;
      noise_covar[f_iter].realization(realization);
      
      for (int sensor_iter=0; sensor_iter< num_sensors; sensor_iter++)
	{
	    noise_realization.push_back(realization[sensor_iter]);
	}
    }
  //  glog.is(DEBUG2) && glog << "Realizations done" << endl;
 
  // array element loop
  for (int elem_iter=0; elem_iter < num_sensors; elem_iter++)
    {

      CSensor hyd;
      
      hyd.initSpectrum(nfft);
      
      for (int f_iter=1; f_iter < num_freqs; f_iter++)
	{
	  int indx = elem_iter + num_sensors * f_iter;
	  hyd.spectrum[f_iter]        = noise_realization[indx].real();
	  hyd.spectrum[nfft-f_iter]   = noise_realization[indx].imag();
	}
      
      // Add to sensor class arrays
      hydrophones[elem_iter].addToSpectrum(hyd.getSpectrum());
    }

  return true;
}

void SimModemRange::correlated_noise(ImpulseResponse impulse_response,
				      int num_samples,
				      vector<vector<double> >& noise)
{
  // generate noise covariances
  generate_noise_covariances(impulse_response);
  
  int num_array_elements = impulse_response.number_array_elements();
  noise.resize(num_array_elements);
  for (int elem_iter=0; elem_iter < num_array_elements; elem_iter++)
    noise[elem_iter].resize(num_samples,0.0);

  int nfft = pow(2,cfg_.nfft_power());
  int fft_blocks = num_samples/(nfft/2) + 2;
  vector<double> win = vecUtils.hann(nfft);
  for (int win_iter=0; win_iter < fft_blocks; win_iter++)
    {
      // random, correlated noise spectra for all array elements
      generate_noise_spectrum(impulse_response);
      // Timeseries
      int offset = (win_iter-1)*(nfft/2);
  // array element loop
      for (int elem_iter=0; elem_iter < num_array_elements; elem_iter++)
	{
	  vector<double> buf = hydrophones[elem_iter].timeseries();
	  for (int fft_iter=0; fft_iter<nfft; fft_iter++)
	    {
	      int indx=fft_iter+offset;
	      if (indx >= 0 && indx < num_samples)
		{
		  noise[elem_iter][indx] += win[fft_iter]*buf[fft_iter];
		}
	    }
	}
    }  
}


// Sensor class

bool CSensor::initSpectrum(int nfft_in)
{
  nfft = nfft_in;
  spectrum.resize(nfft,0.0);
  clearSpectrum();
  //  spectrum.clear();
  //  for (int i=0; i< nfft; i++)
  //    spectrum.push_back(0.0);
  return(true);
}

bool CSensor::clearSpectrum()
{
  for (int i=0; i< nfft; i++)
    spectrum[i]=0.0;
  return(true);
}

bool CSensor::putSpectrum(vector<double> spec_in)
{
  if (nfft == spec_in.size())
    spectrum = spec_in;
  else
    return(false);
  return(true);
}

bool CSensor::addToSpectrum(vector<double> spec_in)
{
  if (nfft == spec_in.size())
    {
      for (int i=0; i< nfft; i++)
	spectrum[i] += spec_in[i];
    }
  else
    return(false);
  return(true);
}

vector<double> CSensor::getSpectrum()
{
  return(spectrum);
}

vector<double> CSensor::timeseries()
{
  double gsl_data[nfft];
  for (int i=0; i< nfft; i++)
    gsl_data[i] = spectrum[i];
  gsl_fft_halfcomplex_radix2_inverse (gsl_data, 1, nfft);
  vector<double> ts;
  for (int i=0; i< nfft; i++)
    ts.push_back(gsl_data[i]);
  return(ts);
}

